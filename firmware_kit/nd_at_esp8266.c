#include "nd_at_esp8266.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { S_SCAN, S_LEN, S_DATA };
enum { W_OK = 1, W_PROMPT = 2, W_SENDOK = 4, W_DONE = 8 };   /* what rx_pump should stop on */

typedef struct {
    const nd_at_io_t *io;
    char win[16]; int wlen;               /* rolling window of the last bytes seen while scanning */
    int st; size_t n;                     /* parser state, bytes still to copy from the current +IPD frame */
    char *resp; size_t cap, rlen;
    int got_ok, got_prompt, got_sendok, err, closed, overflow;
} rx_t;

static int ends_with(const rx_t *r, const char *tok)
{
    size_t k = strlen(tok);
    return (size_t)r->wlen >= k && memcmp(r->win + r->wlen - k, tok, k) == 0;
}

static int response_complete(const rx_t *r)
{
    size_t i, hdr = 0, cl = 0, have_cl = 0;
    if (r->rlen < 16) return 0;
    for (i = 0; i + 3 < r->rlen; i++)
        if (r->resp[i] == '\r' && r->resp[i + 1] == '\n' && r->resp[i + 2] == '\r' && r->resp[i + 3] == '\n') { hdr = i + 4; break; }
    if (!hdr) return 0;
    for (i = 0; i + 15 < hdr; i++)
        if ((r->resp[i] == 'C' || r->resp[i] == 'c') && memcmp(r->resp + i + 1, "ontent-Length:", 14) == 0) { cl = (size_t)strtoul(r->resp + i + 15, NULL, 10); have_cl = 1; break; }
    return have_cl && r->rlen >= hdr + cl;
}

/* feed one byte from the module into the tokenizer / +IPD frame extractor */
static void rx_feed(rx_t *r, unsigned char c)
{
    if (r->st == S_DATA) {
        if (r->rlen + 1 < r->cap) r->resp[r->rlen++] = (char)c; else r->overflow = 1;
        if (--r->n == 0) { r->st = S_SCAN; r->wlen = 0; }
        return;
    }
    if (r->st == S_LEN) {
        if (c >= '0' && c <= '9') r->n = r->n * 10 + (c - '0');
        else if (c == ':') { if (r->n) r->st = S_DATA; else { r->st = S_SCAN; r->wlen = 0; } }
        else { r->st = S_SCAN; r->wlen = 0; }          /* "+IPD,<link>,<len>:" (CIPMUX=1) is not used here */
        return;
    }
    if (r->wlen == (int)sizeof r->win) { memmove(r->win, r->win + 1, sizeof r->win - 1); r->wlen--; }
    r->win[r->wlen++] = (char)c;
    if (ends_with(r, "+IPD,")) { r->st = S_LEN; r->n = 0; r->wlen = 0; }
    else if (ends_with(r, "SEND OK")) { r->got_sendok = 1; r->wlen = 0; }
    else if (ends_with(r, "SEND FAIL")) { r->err = ND_AT_ERR_SEND; r->wlen = 0; }
    else if (ends_with(r, "CLOSED")) { r->closed = 1; r->wlen = 0; }
    else if (ends_with(r, "ERROR") || ends_with(r, "FAIL")) { r->err = ND_AT_ERR_CMD; r->wlen = 0; }
    else if (c == '>') { r->got_prompt = 1; r->wlen = 0; }
    else if (ends_with(r, "OK\r\n") || ends_with(r, "OK")) { /* "OK" alone: only counted when followed by a line end */
        if (ends_with(r, "OK\r\n")) { r->got_ok = 1; r->wlen = 0; }
    }
}

/* read until one of the wanted conditions is met, an error is seen, or `timeout_ms` passes WITHOUT any byte */
static int rx_pump(rx_t *r, int want, uint32_t timeout_ms)
{
    unsigned char buf[32];
    for (;;) {
        int n, i;
        if (r->err) return r->err;
        if (r->overflow) return ND_AT_ERR_OVERFLOW;
        if ((want & W_OK) && r->got_ok) return ND_AT_OK;
        if ((want & W_PROMPT) && r->got_prompt) return ND_AT_OK;
        if ((want & W_SENDOK) && r->got_sendok) return ND_AT_OK;
        if ((want & W_DONE) && (r->closed || response_complete(r))) return ND_AT_OK;
        n = r->io->read(buf, sizeof buf, timeout_ms, r->io->ctx);
        if (n < 0) return ND_AT_ERR_IO;
        if (n == 0) return ND_AT_ERR_TIMEOUT;
        for (i = 0; i < n; i++) rx_feed(r, buf[i]);
    }
}

static void rx_init(rx_t *r, const nd_at_io_t *io, char *resp, size_t cap)
{
    memset(r, 0, sizeof *r);
    r->io = io; r->resp = resp; r->cap = cap;
}

static int send_str(const nd_at_io_t *io, const char *s)
{
    return io->write(s, strlen(s), io->ctx) == 0 ? 0 : ND_AT_ERR_IO;
}

/* "cmd\r\n" then wait for OK */
static int cmd_ok(const nd_at_io_t *io, const char *cmd, uint32_t timeout_ms)
{
    rx_t r; int e;
    rx_init(&r, io, NULL, 0);
    if (send_str(io, cmd) || send_str(io, "\r\n")) return ND_AT_ERR_IO;
    e = rx_pump(&r, W_OK, timeout_ms);
    return e;
}

int nd_at_init(const nd_at_io_t *io)
{
    int e = cmd_ok(io, "AT", 1000);
    if (e) return e;
    if ((e = cmd_ok(io, "ATE0", 1000)) != 0) return e;        /* echo off: otherwise our own commands come back */
    return cmd_ok(io, "AT+CIPMUX=0", 1000);
}

int nd_at_join(const nd_at_io_t *io, const char *ssid, const char *password, uint32_t timeout_ms)
{
    char cmd[160]; int e;
    if (strlen(ssid) + strlen(password) > 100) return ND_AT_ERR_CMD;
    if ((e = cmd_ok(io, "AT+CWMODE=1", 2000)) != 0) return e;
    snprintf(cmd, sizeof cmd, "AT+CWJAP=\"%s\",\"%s\"", ssid, password);
    return cmd_ok(io, cmd, timeout_ms);
}

int nd_at_http(const nd_at_io_t *io, const char *host, uint16_t port, int use_ssl,
               const void *req, size_t req_len, char *resp, size_t resp_cap, size_t *resp_len, uint32_t timeout_ms)
{
    rx_t r; char cmd[128]; const char *p = (const char *)req; size_t off = 0; int e;
    *resp_len = 0;
    rx_init(&r, io, resp, resp_cap);
    snprintf(cmd, sizeof cmd, "AT+CIPSTART=\"%s\",\"%s\",%u", use_ssl ? "SSL" : "TCP", host, (unsigned)port);
    if (send_str(io, cmd) || send_str(io, "\r\n")) return ND_AT_ERR_IO;
    e = rx_pump(&r, W_OK, timeout_ms);
    if (e == ND_AT_ERR_CMD) return ND_AT_ERR_CONNECT;
    if (e) return e;
    while (off < req_len) {                                    /* the request may be longer than one CIPSEND allows */
        size_t n = req_len - off > ND_AT_SEND_CHUNK ? ND_AT_SEND_CHUNK : req_len - off;
        snprintf(cmd, sizeof cmd, "AT+CIPSEND=%u", (unsigned)n);
        r.got_prompt = r.got_sendok = 0;
        if (send_str(io, cmd) || send_str(io, "\r\n")) return ND_AT_ERR_IO;
        if ((e = rx_pump(&r, W_PROMPT, timeout_ms)) != 0) goto fail;
        if (io->write(p + off, n, io->ctx) != 0) { e = ND_AT_ERR_IO; goto fail; }
        if ((e = rx_pump(&r, W_SENDOK, timeout_ms)) != 0) goto fail;
        off += n;
    }
    e = rx_pump(&r, W_DONE, timeout_ms);                       /* collect +IPD frames until Content-Length bytes or CLOSED */
    if (e == ND_AT_OK || r.rlen > 0) { r.resp[r.rlen] = 0; *resp_len = r.rlen; }
    if (e == ND_AT_OK && r.rlen == 0) e = ND_AT_ERR_TIMEOUT;
    if (!r.closed) { send_str(io, "AT+CIPCLOSE\r\n"); }
    return e;
fail:
    send_str(io, "AT+CIPCLOSE\r\n");
    return e;
}
