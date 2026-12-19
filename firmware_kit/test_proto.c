/* Host test on REAL captured server bytes:  gcc -std=c99 -Wall -Wextra -O2 nd_proto.c test_proto.c -o test_proto && ./test_proto examples */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nd_proto.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static size_t slurp(const char *dir, const char *name, char *buf, size_t cap)
{
    char path[256]; FILE *f; size_t n;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    n = fread(buf, 1, cap - 1, f); buf[n] = 0; fclose(f);
    return n;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "examples";
    static char buf[4096], req[2048], body[1536];
    const char *b; size_t bl, n;
    nd_ack_t ack[ND_MAX_BATCH]; nd_hist_t h[10]; uint8_t sex;
    uint32_t seqs[3] = {3, 2, 4};
    int st, k;

    /* 0. the captured examples must be byte exact: HTTP header lines end in CR LF. If git (autocrlf / text=auto) rewrote them,
     *    say so clearly instead of failing mysteriously. firmware_kit/examples must be marked "-text" in .gitattributes. */
    n = slurp(dir, "05_history_csv.res.http", buf, sizeof buf);
    if (!memchr(buf, '\r', n)) { printf("FAIL: examples lost their CR bytes (line-ending conversion). Check .gitattributes: firmware_kit/examples/* -text\n"); return 1; }

    /* 1. ack JSON with ok / duplicate / rejected(range) */
    n = slurp(dir, "03_batch_post_dup_and_reject.res.http", buf, sizeof buf);
    st = nd_http_parse(buf, n, &b, &bl); CHECK(st == 200);
    k = nd_parse_ack_json(b, bl, ack, ND_MAX_BATCH); CHECK(k == 3);
    CHECK(ack[0].seq == 3 && ack[0].k == 0 && nd_may_clear(&ack[0]));
    CHECK(ack[1].seq == 2 && ack[1].k == 1 && nd_may_clear(&ack[1]));            /* duplicate => safe to clear */
    CHECK(ack[2].seq == 4 && ack[2].k == 2 && ack[2].c == 2 && !nd_may_clear(&ack[2]) && nd_is_permanent_reject(&ack[2]));

    /* 2. ack CSV */
    n = slurp(dir, "04_batch_post_csv_ack.res.http", buf, sizeof buf);
    st = nd_http_parse(buf, n, &b, &bl); CHECK(st == 200);
    k = nd_parse_ack_csv(b, bl, seqs, ack, ND_MAX_BATCH); CHECK(k == 1 && ack[0].k == 0 && ack[0].seq == 3);

    /* 3. history CSV: sex,count then newest-first rows with a z that the on-device trend logic can use */
    n = slurp(dir, "05_history_csv.res.http", buf, sizeof buf);
    st = nd_http_parse(buf, n, &b, &bl); CHECK(st == 200);
    k = nd_parse_history_csv(b, bl, &sex, h, 10); CHECK(k == 4 && sex == 1);
    CHECK(h[0].t > h[1].t && h[3].w_g == 5200 && h[3].l_mm == 580 && h[3].z_x100 == -49);

    /* 3b. patient profile (name + DOB) from the history header; old parser above still works on the same bytes */
    {
        uint32_t dob = 7; char nm[24]; char tiny[5];
        CHECK(nd_parse_history_profile(b, bl, &dob, nm, sizeof nm) == 0 && dob > 20200101u && dob < 20991231u && strcmp(nm, "Example Child") == 0);
        CHECK(nd_parse_history_profile(b, bl, &dob, tiny, sizeof tiny) == 0 && strcmp(tiny, "Exam") == 0);          /* truncated, still terminated */
        CHECK(nd_parse_history_profile("1,4\n1,2,3,4,5\n", 14, &dob, nm, sizeof nm) == 0 && dob == 0 && nm[0] == 0);  /* old server */
        CHECK(nd_parse_history_profile("0,0,0,\n", 7, &dob, nm, sizeof nm) == 0 && dob == 0 && nm[0] == 0);           /* unknown child */
        CHECK(nd_parse_history_profile("x,1,2,N", 7, &dob, nm, sizeof nm) == -1 && nd_parse_history_profile(b, bl, &dob, nm, 0) == -1 &&
              nd_parse_history_profile(NULL, 0, &dob, nm, sizeof nm) == -1 && nd_parse_history_profile("1,2,-5,A", 8, &dob, nm, sizeof nm) == -1);
    }

    /* 4. error response */
    n = slurp(dir, "09_error_bad_token.res.http", buf, sizeof buf);
    st = nd_http_parse(buf, n, &b, &bl); CHECK(st == 401 && strstr(b, "\"e\":\"auth\"") != NULL);
    CHECK(nd_parse_ack_json(b, bl, ack, 20) == -1);

    /* 5. building */
    {
        nd_record_t r; memset(&r, 0, sizeof r);
        r.seq = 77; strcpy(r.bcn, "EX0000000001"); r.sex = 1; r.w_g = 5200; r.l_mm = 580; r.bat_mv = 3870; r.z_x100 = ND_Z_UNSET;
        r.t = 0; r.tq = 0; r.m_ms = 1000; strcpy(r.fw, "0.9.1"); r.tmp_x10 = 291;
        n = nd_build_batch(body, sizeof body, "ARIES01", 5000, &r, 1);
        CHECK(n > 0 && strstr(body, "\"seq\":77") && strstr(body, "\"z\":-32768") && strstr(body, "\"tmp\":291") && body[n - 1] == '}');
        CHECK(!strstr(body, "\"name\"") && !strstr(body, "\"dob\""));                  /* optional fields are omitted when unset */
        CHECK(nd_build_batch(body, 40, "ARIES01", 5000, &r, 1) == 0);               /* overflow is detected, not silently truncated */
        strcpy(r.name, "Kumar S/O Raj"); r.dob = 20260423u;
        n = nd_build_batch(body, sizeof body, "ARIES01", 5000, &r, 1);
        CHECK(n > 0 && strstr(body, ",\"name\":\"Kumar S/O Raj\",\"dob\":\"2026-04-23\"}") && body[n - 1] == '}');
        strcpy(r.name, "Bad\"Name"); r.dob = 20261399u;                              /* would break the JSON / be rejected: never sent */
        n = nd_build_batch(body, sizeof body, "ARIES01", 5000, &r, 1);
        CHECK(n > 0 && !strstr(body, "\"name\"") && !strstr(body, "\"dob\""));
        memset(r.name, 'A', sizeof r.name);                                          /* not NUL-terminated: bounded scan, then omitted */
        n = nd_build_batch(body, sizeof body, "ARIES01", 5000, &r, 1);
        CHECK(n > 0 && !strstr(body, "\"name\""));
        memset(r.name, 0, sizeof r.name); r.dob = 0;
        n = nd_http_post(req, sizeof req, "demo.example", "/api/v1/device/records", "TOKEN", body, strlen(body));
        CHECK(n > 0 && strstr(req, "Content-Length: ") && strstr(req, "Connection: close") && !strstr(req, "chunked"));
        printf("built request: %zu bytes\n", n);
    }

    /* 6. robustness: no parser may crash or read out of bounds on garbage, truncated or hostile input.
     *    Buffers are exactly `len` bytes, heap allocated, NOT NUL-terminated, so AddressSanitizer catches any over-read. */
    {
        static const char *files[] = { "02_batch_post.res.http", "03_batch_post_dup_and_reject.res.http", "04_batch_post_csv_ack.res.http",
                                       "05_history_csv.res.http", "06_history_json.res.http", "07_roster_csv.res.http", "09_error_bad_token.res.http" };
        unsigned seed = 12345u; long calls = 0; size_t f, cut, i;
        uint8_t sx; uint32_t pd; char pn[16]; nd_hist_t hh[10]; nd_ack_t aa[ND_MAX_BATCH]; uint32_t sq[ND_MAX_BATCH] = {0};
        CHECK(nd_http_parse(NULL, 0, &b, &bl) == 0 && nd_parse_ack_json(NULL, 0, aa, 20) == -1 && nd_parse_ack_csv(NULL, 0, NULL, aa, 20) == -1 &&
              nd_parse_history_csv(NULL, 0, &sx, hh, 10) == -1);
        for (f = 0; f < sizeof files / sizeof files[0]; f++) {
            size_t m = slurp(dir, files[f], buf, sizeof buf);
            for (cut = 0; cut <= m; cut++) {                                   /* every possible truncation of every real response */
                char *x = malloc(cut ? cut : 1); const char *bb; size_t bn;
                memcpy(x, buf, cut);
                (void)nd_http_parse(x, cut, &bb, &bn);
                if (bb) { nd_parse_ack_json(bb, bn, aa, 20); nd_parse_ack_csv(bb, bn, sq, aa, 20); nd_parse_history_csv(bb, bn, &sx, hh, 10); nd_parse_history_profile(bb, bn, &pd, pn, sizeof pn); }
                nd_parse_ack_json(x, cut, aa, 20); nd_parse_ack_csv(x, cut, sq, aa, 20); nd_parse_history_csv(x, cut, &sx, hh, 10); nd_parse_history_profile(x, cut, &pd, pn, sizeof pn);
                free(x); calls += 7;
            }
            for (i = 0; i < 3000; i++) {                                       /* random byte flips of every real response */
                size_t k, flips = 1 + (seed = seed * 1103515245u + 12345u) % 6; char *x = malloc(m ? m : 1); const char *bb; size_t bn;
                memcpy(x, buf, m);
                for (k = 0; k < flips && m; k++) { seed = seed * 1103515245u + 12345u; x[(seed >> 8) % m] = (char)(seed >> 3); }
                (void)nd_http_parse(x, m, &bb, &bn);
                if (bb) { nd_parse_ack_json(bb, bn, aa, 20); nd_parse_ack_csv(bb, bn, sq, aa, 20); nd_parse_history_csv(bb, bn, &sx, hh, 10); nd_parse_history_profile(bb, bn, &pd, pn, sizeof pn); }
                free(x); calls += 4;
            }
        }
        for (i = 0; i < 20000; i++) {                                          /* pure random garbage */
            size_t k, l = (seed = seed * 1103515245u + 12345u) % 96; char *x = malloc(l ? l : 1); const char *bb; size_t bn;
            for (k = 0; k < l; k++) { seed = seed * 1103515245u + 12345u; x[k] = (char)(seed >> 11); }
            (void)nd_http_parse(x, l, &bb, &bn);
            nd_parse_ack_json(x, l, aa, 20); nd_parse_ack_csv(x, l, sq, aa, 20); nd_parse_history_csv(x, l, &sx, hh, 10); nd_parse_history_profile(x, l, &pd, pn, sizeof pn);
            free(x); calls += 4;
        }
        printf("fuzz: %ld parser calls on truncated, corrupted and random input: no crash\n", calls);
    }
    CHECK(nd_backoff_ms(0) == 1000 && nd_backoff_ms(3) == 8000 && nd_backoff_ms(20) == 60000);
    printf("%s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails != 0;
}
