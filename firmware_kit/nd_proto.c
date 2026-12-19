#include "nd_proto.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int name_ok(const char *s)
{
    size_t i;
    for (i = 0; i < 60 && s[i]; i++) {                         /* bounded: a non-terminated buffer is never read past 60 bytes */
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

size_t nd_build_batch(char *out, size_t cap, const char *dev, uint32_t mn_ms, const nd_record_t *r, size_t n)
{
    size_t pos = 0, i;
    int k = snprintf(out, cap, "{\"dev\":\"%s\",\"mn\":%lu,\"r\":[", dev, (unsigned long)mn_ms);
    if (k < 0 || (size_t)k >= cap || n == 0 || n > ND_MAX_BATCH) return 0;
    pos = (size_t)k;
    for (i = 0; i < n; i++) {
        const nd_record_t *x = &r[i];
        k = snprintf(out + pos, cap - pos,
                     "%s{\"seq\":%lu,\"ep\":%u,\"bcn\":\"%s\",\"sex\":%u,\"w\":%u,\"l\":%u,\"mode\":%u,\"bat\":%u,\"z\":%d,\"fl\":%u,\"t\":%lu,\"tq\":%u,\"m\":%lu,\"fw\":\"%s\"",
                     i ? "," : "", (unsigned long)x->seq, x->ep, x->bcn, x->sex, x->w_g, x->l_mm, x->mode, x->bat_mv, x->z_x100,
                     x->fl, (unsigned long)x->t, x->tq, (unsigned long)x->m_ms, x->fw);
        if (k < 0 || (size_t)k >= cap - pos) return 0;
        pos += (size_t)k;
        if (x->tmp_x10 != ND_TMP_NONE) {
            k = snprintf(out + pos, cap - pos, ",\"tmp\":%d", x->tmp_x10);
            if (k < 0 || (size_t)k >= cap - pos) return 0;
            pos += (size_t)k;
        }
        if (name_ok(x->name)) {                                  /* optional profile: invalid values are left out, never sent */
            k = snprintf(out + pos, cap - pos, ",\"name\":\"%s\"", x->name);
            if (k < 0 || (size_t)k >= cap - pos) return 0;
            pos += (size_t)k;
        }
        if (x->dob && dob_ok(x->dob)) {
            k = snprintf(out + pos, cap - pos, ",\"dob\":\"%04lu-%02lu-%02lu\"", (unsigned long)(x->dob / 10000u),
                         (unsigned long)((x->dob / 100u) % 100u), (unsigned long)(x->dob % 100u));
            if (k < 0 || (size_t)k >= cap - pos) return 0;
            pos += (size_t)k;
        }
        if (pos + 2 >= cap) return 0;
        out[pos++] = '}';
    }
    if (pos + 3 > cap) return 0;
    out[pos++] = ']'; out[pos++] = '}'; out[pos] = 0;
    return pos;
}

size_t nd_http_post(char *out, size_t cap, const char *host, const char *path, const char *token, const char *body, size_t body_len)
{
    int k = snprintf(out, cap, "POST %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nAuthorization: Bearer %s\r\n"
                               "Content-Type: application/json\r\nContent-Length: %lu\r\n\r\n", path, host, token, (unsigned long)body_len);
    if (k < 0 || (size_t)k + body_len + 1 > cap) return 0;
    memcpy(out + k, body, body_len);
    out[(size_t)k + body_len] = 0;
    return (size_t)k + body_len;
}

size_t nd_http_get(char *out, size_t cap, const char *host, const char *path, const char *token)
{
    int k = snprintf(out, cap, "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nAuthorization: Bearer %s\r\n\r\n", path, host, token);
    return (k < 0 || (size_t)k >= cap) ? 0 : (size_t)k;
}

/* bounded decimal parser: reads an optional sign and digits strictly inside [p,end); returns the first unparsed byte or NULL if there was no number */
static const char *parse_long(const char *p, const char *end, long *v)
{
    int neg = 0; long x = 0; const char *s = p;
    if (!p || p >= end) return NULL;
    if (*p == '-') { neg = 1; p++; } else if (*p == '+') p++;
    if (p >= end || *p < '0' || *p > '9') return NULL;
    while (p < end && *p >= '0' && *p <= '9') { if (x < 100000000L) x = x * 10 + (*p - '0'); p++; }
    (void)s; *v = neg ? -x : x;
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
    const char *end, *cl; long status = 0;
    *body = NULL; *body_len = 0;
    if (!resp || len < 12 || memcmp(resp, "HTTP/1.", 7) != 0) return 0;
    if (!parse_long(resp + 9, resp + len, &status) || status < 100 || status > 599) return 0;
    end = find(resp, len, "\r\n\r\n");
    if (!end) return 0;
    *body = end + 4;
    *body_len = len - (size_t)(*body - resp);
    cl = find(resp, (size_t)(end - resp), "ontent-Length:");   /* header names are case-insensitive: skip the first letter */
    if (cl) {
        long v = 0; const char *q = cl + 14;
        while (q < end && *q == ' ') q++;
        if (parse_long(q, end, &v) && v >= 0 && (size_t)v < *body_len) *body_len = (size_t)v;
    }
    return (int)status;
}

/* parse the unsigned/signed integer that follows `key` (like "\"s\":") inside [p,end) */
static const char *num_after(const char *p, const char *end, const char *key, long *v)
{
    const char *q = find(p, (size_t)(end - p), key);
    if (!q) return NULL;
    return parse_long(q + strlen(key), end, v);
}

int nd_parse_ack_json(const char *body, size_t len, nd_ack_t *out, int max)
{
    const char *p, *end, *obj, *close;
    int n = 0;
    long v;
    if (!body || !out) return -1;
    end = body + len;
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
    const char *p, *end, *e;
    int n = 0;
    long k, c;
    if (!body || !out) return -1;
    p = body; end = body + len;
    while (p < end && n < max) {
        e = parse_long(p, end, &k);
        if (!e) return -1;
        c = 0;
        if (e < end && *e == ',') { e = parse_long(e + 1, end, &c); if (!e) return -1; }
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
    const char *p, *end, *e;
    long cnt, v[5], sx;
    int n = 0, j;
    if (!body || !sex || !out) return -1;
    p = body; end = body + len;
    e = parse_long(p, end, &sx);
    if (!e || e >= end || *e != ',') return -1;
    *sex = (uint8_t)sx;
    e = parse_long(e + 1, end, &cnt);
    if (!e) return -1;
    while (e < end && *e != '\n') e++;
    p = e < end ? e + 1 : end;
    while (p < end && n < max && n < cnt) {
        for (j = 0; j < 5; j++) {
            e = parse_long(p, end, &v[j]);
            if (!e) return -1;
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
    e = parse_long(body, end, &v);                              /* sex */
    if (!e || e >= end || *e != ',') return -1;
    e = parse_long(e + 1, end, &v);                             /* count */
    if (!e) return -1;
    if (e >= end || *e != ',') return 0;                        /* older server: no profile fields */
    e = parse_long(e + 1, end, &v);                             /* dob_yyyymmdd (0 = unknown) */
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
