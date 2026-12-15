#include "nd_proto.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

uint32_t nd_backoff_ms(uint8_t attempt)
{
    uint32_t d = 1000u << (attempt > 6 ? 6 : attempt);
    return d > 60000u ? 60000u : d;
}
