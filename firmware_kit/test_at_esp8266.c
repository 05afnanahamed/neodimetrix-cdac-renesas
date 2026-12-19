/* Host test for nd_at_esp8266.c: a FAKE ESP8266 (AT firmware) between the driver and the REAL server.
 *   make test_at HOST=127.0.0.1 PORT=8000 TOKEN=ndm_... DEV=ARIES01        (needs a running server, Linux/macOS/WSL)
 * The fake modem is written from the AT manual as understood by the authors, NOT from a real module: it proves the driver's
 * framing/parsing/queue logic, not the real module's behaviour. */
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "nd_at_esp8266.h"
#include "nd_proto.h"

typedef struct {
    int sock, echo, data_mode; size_t data_left;
    char line[300]; int ll;
    unsigned char out[32768]; size_t head, tail;
    const char *host; int port;
    int chunk_max, ipd_max, send_limit;            /* behaviour knobs */
    int fail_send, silent;                          /* fault injection */
    size_t sent_bytes; int cipsend_calls;
} modem_t;

static void q(modem_t *m, const void *d, size_t n) { if (m->tail + n < sizeof m->out) { memcpy(m->out + m->tail, d, n); m->tail += n; } }
static void qs(modem_t *m, const char *s) { q(m, s, strlen(s)); }

static int tcp_connect(const char *host, int port)
{
    struct sockaddr_in a; int s = socket(AF_INET, SOCK_STREAM, 0);
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &a.sin_addr) != 1) { close(s); return -1; }
    if (connect(s, (struct sockaddr *)&a, sizeof a) != 0) { close(s); return -1; }
    return s;
}

static void command(modem_t *m, const char *c)
{
    int n;
    if (m->silent) return;
    if (m->echo) { qs(m, c); qs(m, "\r\n"); }
    if (strcmp(c, "ATE0") == 0) { m->echo = 0; qs(m, "\r\nOK\r\n"); }
    else if (strcmp(c, "AT") == 0 || strcmp(c, "AT+CIPMUX=0") == 0 || strcmp(c, "AT+CWMODE=1") == 0) qs(m, "\r\nOK\r\n");
    else if (strncmp(c, "AT+CWJAP=", 9) == 0) qs(m, "WIFI CONNECTED\r\nWIFI GOT IP\r\n\r\nOK\r\n");
    else if (strncmp(c, "AT+CIPSTART=", 12) == 0) {
        if (m->sock >= 0) { qs(m, "ALREADY CONNECTED\r\n\r\nERROR\r\n"); return; }
        m->sock = tcp_connect(m->host, m->port);
        if (m->sock < 0) qs(m, "\r\nERROR\r\nCLOSED\r\n"); else qs(m, "CONNECT\r\n\r\nOK\r\n");
    } else if (sscanf(c, "AT+CIPSEND=%d", &n) == 1) {
        m->cipsend_calls++;
        if (m->sock < 0 || n <= 0 || n > m->send_limit) { qs(m, "\r\nERROR\r\n"); return; }
        m->data_mode = 1; m->data_left = (size_t)n;
        qs(m, "\r\nOK\r\n\r\n>");
    } else if (strcmp(c, "AT+CIPCLOSE") == 0) {
        if (m->sock >= 0) { close(m->sock); m->sock = -1; qs(m, "CLOSED\r\n\r\nOK\r\n"); } else qs(m, "\r\nERROR\r\n");
    } else qs(m, "\r\nERROR\r\n");
}

static int m_write(const void *d, size_t len, void *ctx)
{
    modem_t *m = ctx; const unsigned char *p = d; size_t i;
    for (i = 0; i < len; i++) {
        if (m->data_mode) {
            if (m->sock >= 0 && write(m->sock, &p[i], 1) != 1) return -1;
            m->sent_bytes++;
            if (--m->data_left == 0) {
                m->data_mode = 0;
                if (m->fail_send) { qs(m, "\r\nSEND FAIL\r\n"); m->fail_send = 0; }
                else qs(m, "\r\nRecv bytes\r\n\r\nSEND OK\r\n");
            }
        } else if (p[i] == '\n') { m->line[m->ll] = 0; if (m->ll && m->line[m->ll - 1] == '\r') m->line[--m->ll] = 0; if (m->ll) command(m, m->line); m->ll = 0; }
        else if (m->ll < (int)sizeof m->line - 1) m->line[m->ll++] = (char)p[i];
    }
    return 0;
}

static void poll_server(modem_t *m, int wait_ms)
{
    fd_set f; struct timeval tv; unsigned char buf[2048]; ssize_t n;
    if (m->sock < 0) return;
    FD_ZERO(&f); FD_SET(m->sock, &f); tv.tv_sec = wait_ms / 1000; tv.tv_usec = (wait_ms % 1000) * 1000;
    if (select(m->sock + 1, &f, NULL, NULL, &tv) <= 0) return;
    n = read(m->sock, buf, sizeof buf);
    if (n <= 0) { close(m->sock); m->sock = -1; qs(m, "CLOSED\r\n"); return; }
    for (ssize_t off = 0; off < n; ) {                         /* split into +IPD frames like the module does */
        int k = (int)(n - off) < m->ipd_max ? (int)(n - off) : m->ipd_max; char h[24];
        snprintf(h, sizeof h, "\r\n+IPD,%d:", k); qs(m, h); q(m, buf + off, (size_t)k); off += k;
    }
}

static int m_read(void *b, size_t max, uint32_t timeout_ms, void *ctx)
{
    modem_t *m = ctx; uint32_t waited = 0;
    while (m->head == m->tail) {
        if (waited >= timeout_ms) return 0;
        poll_server(m, 20); waited += 20;
        if (m->head == m->tail && m->sock < 0) { struct timespec ts = {0, 20000000L}; nanosleep(&ts, NULL); }
    }
    size_t avail = m->tail - m->head, n = 1 + (size_t)(rand() % m->chunk_max);   /* random fragmentation */
    if (n > avail) { n = avail; }
    if (n > max) { n = max; }
    memcpy(b, m->out + m->head, n); m->head += n;
    if (m->head == m->tail) m->head = m->tail = 0;
    return (int)n;
}

static modem_t mk(const char *host, int port, int chunk, int ipd) { modem_t m; memset(&m, 0, sizeof m); m.sock = -1; m.echo = 1; m.host = host; m.port = port; m.chunk_max = chunk; m.ipd_max = ipd; m.send_limit = 2048; return m; }

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static size_t build_request(char *req, size_t cap, uint32_t seq0, const char *host, const char *token, const char *dev, int nrec)
{
    static nd_record_t r[ND_MAX_BATCH]; static char body[8192]; int i;
    for (i = 0; i < nrec; i++) {
        memset(&r[i], 0, sizeof r[i]);
        r[i].seq = seq0 + (uint32_t)i; snprintf(r[i].bcn, sizeof r[i].bcn, "ATT%09d", i % 3); r[i].sex = 1;
        r[i].w_g = (uint16_t)(5000 + i * 10); r[i].l_mm = (uint16_t)(600 + i); r[i].bat_mv = 3800; r[i].z_x100 = ND_Z_UNSET; r[i].tmp_x10 = ND_TMP_NONE;
        r[i].t = (uint32_t)time(NULL) - 100 + (uint32_t)i; r[i].tq = 2; r[i].m_ms = 1000u * (uint32_t)i; strcpy(r[i].fw, "at-test");
    }
    size_t bl = nd_build_batch(body, sizeof body, dev, 5000, r, (size_t)nrec);
    return nd_http_post(req, cap, host, "/api/v1/device/records", token, body, bl);
}

int main(int argc, char **argv)
{
    const char *host = argc > 1 ? argv[1] : "127.0.0.1"; int port = argc > 2 ? atoi(argv[2]) : 8000;
    const char *token = argc > 3 ? argv[3] : ""; const char *dev = argc > 4 ? argv[4] : "";
    static char req[10240], resp[4096]; size_t rl, resp_len; nd_ack_t ack[ND_MAX_BATCH]; const char *b; size_t bl;
    uint32_t seq0 = (uint32_t)time(NULL) * 10u; int e, k, i;
    int chunks[3] = {7, 1, 64}, ipds[3] = {1460, 16, 1460};
    srand(12345);
    if (!*token || !*dev) { printf("usage: %s host port token dev\n", argv[0]); return 2; }

    for (i = 0; i < 3; i++) {                                   /* A) full exchange, three fragmentation patterns */
        modem_t m = mk(host, port, chunks[i], ipds[i]); nd_at_io_t io = { m_write, m_read, &m };
        printf("A%d: 20-record batch, modem delivers <=%d bytes per read, +IPD frames <=%d bytes\n", i + 1, chunks[i], ipds[i]);
        CHECK(nd_at_init(&io) == ND_AT_OK);
        CHECK(nd_at_join(&io, "ssid", "pw", 5000) == ND_AT_OK);
        rl = build_request(req, sizeof req, seq0 + 100u * (uint32_t)i, host, token, dev, 20); CHECK(rl > 3000);
        e = nd_at_http(&io, host, (uint16_t)port, 0, req, rl, resp, sizeof resp, &resp_len, 3000); CHECK(e == ND_AT_OK);
        CHECK(m.cipsend_calls >= 3 && m.sent_bytes == rl);        /* >2 CIPSEND calls: the request really was split */
        k = nd_http_parse(resp, resp_len, &b, &bl); CHECK(k == 200);
        k = nd_parse_ack_json(b, bl, ack, ND_MAX_BATCH); CHECK(k == 20);
        for (int j = 0; j < k; j++) CHECK(ack[j].k == 0 && nd_may_clear(&ack[j]));
        printf("    cipsend calls=%d, bytes sent=%zu, response=%zu bytes, acks=%d all ok\n", m.cipsend_calls, m.sent_bytes, resp_len, k);
        /* resend the same batch: every record must come back as duplicate (k=1), and is still safe to clear */
        { modem_t m2 = mk(host, port, chunks[i], ipds[i]); nd_at_io_t io2 = { m_write, m_read, &m2 };
          nd_at_init(&io2);
          e = nd_at_http(&io2, host, (uint16_t)port, 0, req, rl, resp, sizeof resp, &resp_len, 3000); CHECK(e == ND_AT_OK);
          nd_http_parse(resp, resp_len, &b, &bl); k = nd_parse_ack_json(b, bl, ack, ND_MAX_BATCH); CHECK(k == 20);
          for (int j = 0; j < k; j++) CHECK(ack[j].k == 1 && nd_may_clear(&ack[j])); }
    }

    { printf("B: SEND FAIL injected -> error, queue must be kept\n");           /* B) module reports SEND FAIL */
      modem_t m = mk(host, port, 7, 1460); nd_at_io_t io = { m_write, m_read, &m }; m.fail_send = 1; nd_at_init(&io);
      rl = build_request(req, sizeof req, seq0 + 900u, host, token, dev, 2);
      e = nd_at_http(&io, host, (uint16_t)port, 0, req, rl, resp, sizeof resp, &resp_len, 2000); CHECK(e == ND_AT_ERR_SEND); }
    { printf("C: modem silent -> timeout\n");
      modem_t m = mk(host, port, 7, 1460); nd_at_io_t io = { m_write, m_read, &m }; m.silent = 1;
      CHECK(nd_at_init(&io) == ND_AT_ERR_TIMEOUT); }
    { printf("D: connection refused -> connect error\n");
      modem_t m = mk(host, 1, 7, 1460); nd_at_io_t io = { m_write, m_read, &m }; nd_at_init(&io);
      rl = build_request(req, sizeof req, seq0 + 950u, host, token, dev, 1);
      e = nd_at_http(&io, host, 1, 0, req, rl, resp, sizeof resp, &resp_len, 2000); CHECK(e == ND_AT_ERR_CONNECT); }
    { printf("E: response buffer too small -> overflow error\n");
      modem_t m = mk(host, port, 7, 1460); nd_at_io_t io = { m_write, m_read, &m }; nd_at_init(&io);
      rl = build_request(req, sizeof req, seq0 + 960u, host, token, dev, 20); char small[200];
      e = nd_at_http(&io, host, (uint16_t)port, 0, req, rl, small, sizeof small, &resp_len, 2000); CHECK(e == ND_AT_ERR_OVERFLOW); }
    { printf("F: bad token -> HTTP 401 arrives intact, driver reports success (transport worked)\n");
      modem_t m = mk(host, port, 3, 1460); nd_at_io_t io = { m_write, m_read, &m }; nd_at_init(&io);
      rl = build_request(req, sizeof req, seq0 + 970u, host, "ndm_wrong", dev, 1);
      e = nd_at_http(&io, host, (uint16_t)port, 0, req, rl, resp, sizeof resp, &resp_len, 2000); CHECK(e == ND_AT_OK);
      CHECK(nd_http_parse(resp, resp_len, &b, &bl) == 401); }
    printf("%s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails != 0;
}
