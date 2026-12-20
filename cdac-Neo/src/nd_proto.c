#include "nd_proto.h"
#include <stdlib.h>
#include <string.h>

static size_t nd_ap_s(char *out, size_t pos, size_t cap, const char *str) {
    if (!str) return pos;
    while (*str && pos + 1 < cap) out[pos++] = *str++;
    if (cap > 0) out[pos] = 0;
    return (*str) ? 0 : pos;
}
static size_t nd_ap_u(char *out, size_t pos, size_t cap, uint32_t v) {
    char tmp[12]; size_t n = 0;
    do { tmp[n++] = (char)('0' + (v % 10)); v /= 10; } while (v > 0);
    if (pos + n >= cap) return 0;
    while (n > 0) out[pos++] = tmp[--n];
    out[pos] = 0;
    return pos;
}
static size_t nd_ap_i(char *out, size_t pos, size_t cap, int32_t v) {
    if (v < 0) {
        if (pos + 2 >= cap) return 0;
        out[pos++] = '-';
        return nd_ap_u(out, pos, cap, (uint32_t)(-(int64_t)v));
    }
    return nd_ap_u(out, pos, cap, (uint32_t)v);
}


static int name_ok(const char *s)
{
    size_t i;
    for (i = 0; i < 60 && s[i]; i++) {
        char c = s[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '.' || c == '\'' || c == '/' || c == '-')) return 0;
    }
    return i > 0 && i < 61 && s[i] == '\0';
}

static int dob_ok(uint32_t d)
{
    uint32_t y = d / 10000u, m = (d / 100u) % 100u, dd = d % 100u;
    return y >= 1990u && y <= 2100u && m >= 1u && m <= 12u && dd >= 1u && dd <= 31u;
}

static size_t nd_ap_u_pad(char *out, size_t pos, size_t cap, uint32_t v, uint8_t digits) {
    char tmp[12]; uint8_t n = 0;
    do { tmp[n++] = (char)('0' + (v % 10)); v /= 10; } while (v > 0 && n < sizeof(tmp));
    while (n < digits && n < sizeof(tmp)) tmp[n++] = '0';
    if (pos + n >= cap) return 0;
    while (n > 0) out[pos++] = tmp[--n];
    out[pos] = 0;
    return pos;
}

size_t nd_build_batch(char *out, size_t cap, const char *dev, uint32_t mn_ms, const nd_record_t *r, size_t n)
{
    size_t pos = 0, i;
    if (n == 0 || n > ND_MAX_BATCH || cap < 32) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, "{\"dev\":\""))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, dev))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, "\",\"mn\":"))) return 0;
    if (!(pos = nd_ap_u(out, pos, cap, mn_ms))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, ",\"r\":["))) return 0;
    for (i = 0; i < n; i++) {
        const nd_record_t *x = &r[i];
        if (i && !(pos = nd_ap_s(out, pos, cap, ","))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, "{\"seq\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->seq))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"ep\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->ep))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"bcn\":\""))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, x->bcn))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, "\",\"sex\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->sex))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"w\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->w_g))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"l\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->l_mm))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"mode\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->mode))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"bat\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->bat_mv))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"z\":"))) return 0;
        if (!(pos = nd_ap_i(out, pos, cap, x->z_x100))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"fl\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->fl))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"t\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->t))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"tq\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->tq))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"m\":"))) return 0;
        if (!(pos = nd_ap_u(out, pos, cap, x->m_ms))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, ",\"fw\":\""))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, x->fw))) return 0;
        if (!(pos = nd_ap_s(out, pos, cap, "\""))) return 0;
        if (x->tmp_x10 != ND_TMP_NONE) {
            if (!(pos = nd_ap_s(out, pos, cap, ",\"tmp\":"))) return 0;
            if (!(pos = nd_ap_i(out, pos, cap, x->tmp_x10))) return 0;
        }
        if (name_ok(x->name)) {
            if (!(pos = nd_ap_s(out, pos, cap, ",\"name\":\""))) return 0;
            if (!(pos = nd_ap_s(out, pos, cap, x->name))) return 0;
            if (!(pos = nd_ap_s(out, pos, cap, "\""))) return 0;
        }
        if (x->dob && dob_ok(x->dob)) {
            if (!(pos = nd_ap_s(out, pos, cap, ",\"dob\":\""))) return 0;
            if (!(pos = nd_ap_u_pad(out, pos, cap, x->dob / 10000u, 4))) return 0;
            if (!(pos = nd_ap_s(out, pos, cap, "-"))) return 0;
            if (!(pos = nd_ap_u_pad(out, pos, cap, (x->dob / 100u) % 100u, 2))) return 0;
            if (!(pos = nd_ap_s(out, pos, cap, "-"))) return 0;
            if (!(pos = nd_ap_u_pad(out, pos, cap, x->dob % 100u, 2))) return 0;
            if (!(pos = nd_ap_s(out, pos, cap, "\""))) return 0;
        }
        if (!(pos = nd_ap_s(out, pos, cap, "}"))) return 0;
    }
    if (!(pos = nd_ap_s(out, pos, cap, "]}"))) return 0;
    return pos;
}

size_t nd_http_post(char *out, size_t cap, const char *host, const char *path, const char *token, const char *body, size_t body_len)
{
    size_t pos = 0;
    if (!(pos = nd_ap_s(out, pos, cap, "POST "))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, path))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, " HTTP/1.1\r\nHost: "))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, host))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, "\r\nConnection: close\r\nAuthorization: Bearer "))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, token ? token : ""))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, "\r\nContent-Type: application/json\r\nContent-Length: "))) return 0;
    if (!(pos = nd_ap_u(out, pos, cap, (uint32_t)body_len))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, "\r\n\r\n"))) return 0;
    if (pos + body_len + 1 > cap) return 0;
    memcpy(out + pos, body, body_len);
    out[pos + body_len] = 0;
    return pos + body_len;
}

size_t nd_http_get(char *out, size_t cap, const char *host, const char *path, const char *token)
{
    size_t pos = 0;
    if (!(pos = nd_ap_s(out, pos, cap, "GET "))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, path))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, " HTTP/1.1\r\nHost: "))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, host))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, "\r\nConnection: close\r\nAuthorization: Bearer "))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, token ? token : ""))) return 0;
    if (!(pos = nd_ap_s(out, pos, cap, "\r\n\r\n"))) return 0;
    return pos;
}

static const char *parse_long(const char *p, const char *end, long *v)
{
    int neg = 0; long x = 0;
    if (!p || p >= end) return NULL;
    if (*p == '-') { neg = 1; p++; } else if (*p == '+') p++;
    if (p >= end || *p < '0' || *p > '9') return NULL;
    while (p < end && *p >= '0' && *p <= '9') { if (x < 100000000L) x = x * 10 + (*p - '0'); p++; }
    *v = neg ? -x : x;
    return p;
}

static const char *find(const char *s, size_t len, const char *needle)
{
    size_t nl = strlen(needle), i;
    if (nl > len) return NULL;
    for (i = 0; i + nl <= len; i++) if (memcmp(s + i, needle, nl) == 0) return s + i;
    return NULL;
}

int nd_http_parse(const char *resp, size_t len, const char **body, size_t *body_len)
{
    const char *end, *cl;
    int status;
    *body = NULL; *body_len = 0;
    if (len < 12 || memcmp(resp, "HTTP/1.", 7) != 0) return 0;
    status = atoi(resp + 9);
    end = find(resp, len, "\r\n\r\n");
    if (!end) return 0;
    *body = end + 4;
    *body_len = len - (size_t)(*body - resp);
    cl = find(resp, (size_t)(end - resp), "ontent-Length:");   /* header names are case-insensitive: skip the first letter */
    if (cl) { size_t v = (size_t)strtoul(cl + 14, NULL, 10); if (v < *body_len) *body_len = v; }
    return status;
}

/* parse the unsigned/signed integer that follows `key` (like "\"s\":") inside [p,end) */
static const char *num_after(const char *p, const char *end, const char *key, long *v)
{
    const char *q = find(p, (size_t)(end - p), key);
    char *e;
    if (!q) return NULL;
    q += strlen(key);
    *v = strtol(q, &e, 10);
    return e == q ? NULL : e;
}

int nd_parse_ack_json(const char *body, size_t len, nd_ack_t *out, int max)
{
    const char *p = body, *end = body + len, *obj, *close;
    int n = 0;
    long v;
    if (!find(body, len, "\"ok\":1")) return -1;
    p = find(body, len, "\"r\":[");
    if (!p) return -1;
    p += 5;
    while (n < max && (obj = find(p, (size_t)(end - p), "{")) != NULL) {
        close = find(obj, (size_t)(end - obj), "}");
        if (!close) return -1;
        if (!num_after(obj, close, "\"s\":", &v)) return -1;
        out[n].seq = (int32_t)v;
        if (!num_after(obj, close, "\"k\":", &v)) return -1;
        out[n].k = (uint8_t)v;
        out[n].c = num_after(obj, close, "\"c\":", &v) ? (uint8_t)v : 0;
        n++;
        p = close + 1;
    }
    return n;
}

int nd_parse_ack_csv(const char *body, size_t len, const uint32_t *seqs, nd_ack_t *out, int max)
{
    const char *p = body, *end = body + len;
    int n = 0;
    while (p < end && n < max) {
        char *e;
        long k = strtol(p, &e, 10), c = 0;
        if (e == p) return -1;
        if (e < end && *e == ',') c = strtol(e + 1, &e, 10);
        out[n].seq = seqs ? (int32_t)seqs[n] : -1;
        out[n].k = (uint8_t)k; out[n].c = (uint8_t)c;
        n++;
        while (e < end && *e != '\n') e++;
        p = e < end ? e + 1 : end;
    }
    return n;
}

int nd_parse_history_csv(const char *body, size_t len, uint8_t *sex, nd_hist_t *out, int max)
{
    const char *p = body, *end = body + len;
    char *e;
    long cnt, v[5];
    int n = 0, j;
    *sex = (uint8_t)strtol(p, &e, 10);
    if (e == p || *e != ',') return -1;
    cnt = strtol(e + 1, &e, 10);
    while (e < end && *e != '\n') e++;
    p = e < end ? e + 1 : end;
    while (p < end && n < max && n < cnt) {
        for (j = 0; j < 5; j++) {
            v[j] = strtol(p, &e, 10);
            if (e == p) return -1;
            p = (j < 4 && e < end && *e == ',') ? e + 1 : e;
        }
        out[n].t = (uint32_t)v[0]; out[n].w_g = (uint16_t)v[1]; out[n].l_mm = (uint16_t)v[2];
        out[n].z_x100 = (int16_t)v[3]; out[n].fl = (uint16_t)v[4];
        n++;
        while (p < end && *p != '\n') p++;
        if (p < end) p++;
    }
    return n;
}


int nd_parse_history_profile(const char *body, size_t len, uint32_t *dob, char *name, size_t name_cap)
{
    const char *end, *e;
    long v;
    size_t n = 0;
    if (!body || !dob || !name || name_cap == 0) return -1;
    *dob = 0; name[0] = '\0';
    end = body + len;
    e = parse_long(body, end, &v);
    if (!e || e >= end || *e != ',') return -1;
    e = parse_long(e + 1, end, &v);
    if (!e) return -1;
    if (e >= end || *e != ',') return 0;
    e = parse_long(e + 1, end, &v);
    if (!e || v < 0) return -1;
    *dob = (uint32_t)v;
    if (e < end && *e == ',') {
        for (e++; e < end && *e != '\r' && *e != '\n' && n + 1 < name_cap; e++) name[n++] = *e;
        name[n] = '\0';
    }
    return 0;
}

uint32_t nd_backoff_ms(uint8_t attempt)
{
    uint32_t d = 1000u << (attempt > 6 ? 6 : attempt);
    return d > 60000u ? 60000u : d;
}
