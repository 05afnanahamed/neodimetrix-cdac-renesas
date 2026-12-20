/* Neo Dimetrix device protocol helpers: no malloc, no JSON library, no floating point. C99.
 * Works for ARIES v3 (ESP8266 AT bridge) and RA6E2 (DA16600): it only builds and parses byte buffers;
 * sending them over the module (AT+CIPSEND etc.) is the transport adapter's job. */
#ifndef ND_PROTO_H
#define ND_PROTO_H
#include <stddef.h>
#include <stdint.h>

#define ND_MAX_BATCH 20
#define ND_Z_UNSET (-32768)

typedef struct {
    uint32_t seq;      /* persistent, never reused; write to SD BEFORE the record is queued */
    uint16_t ep;       /* epoch: bump (random 16-bit) if the counter was lost (SD replaced) */
    char     bcn[21];  /* birth-certificate number, 6..20 chars A-Z 0-9 - / */
    uint8_t  sex;      /* 0 unknown, 1 male, 2 female */
    uint16_t w_g;      /* grams */
    uint16_t l_mm;     /* millimetres */
    uint8_t  mode;     /* 0 recumbent, 1 standing */
    int16_t  tmp_x10;  /* C x10, or ND_TMP_NONE */
    uint16_t bat_mv;
    int16_t  z_x100;   /* device WFL z x100 or ND_Z_UNSET */
    uint16_t fl;       /* flag bits, see DEVICE_INTEGRATION.md */
    uint32_t t;        /* unix seconds, 0 if clock unknown */
    uint8_t  tq;       /* 0 none, 1 manual, 2 server-synced */
    uint32_t m_ms;     /* monotonic ms since boot when measured */
    char     fw[13];
    char     name[61]; /* OPTIONAL child name, A-Z a-z 0-9 space . ' / - (no comma, no quote); "" = not sent. Zero the struct first. */
    uint32_t dob;      /* OPTIONAL date of birth as YYYYMMDD (e.g. 20260423); 0 = not sent */
} nd_record_t;
#define ND_TMP_NONE 32767

typedef struct { int32_t seq; uint8_t k; uint8_t c; } nd_ack_t;   /* k: 0 ok, 1 duplicate, 2 rejected */
typedef struct { uint32_t t; uint16_t w_g, l_mm; int16_t z_x100; uint16_t fl; } nd_hist_t;

/* --- building ------------------------------------------------------------------------------ */
/* JSON body of POST /api/v1/device/records. Returns length, or 0 if `cap` is too small. */
size_t nd_build_batch(char *out, size_t cap, const char *dev, uint32_t mn_ms, const nd_record_t *r, size_t n);
/* Complete HTTP/1.1 request (headers + body, Content-Length, Connection: close). Returns length or 0. */
size_t nd_http_post(char *out, size_t cap, const char *host, const char *path, const char *token, const char *body, size_t body_len);
size_t nd_http_get(char *out, size_t cap, const char *host, const char *path, const char *token);

/* --- parsing ------------------------------------------------------------------------------- */
/* Splits an HTTP response: returns the status code (0 if malformed), sets *body to the body start and *body_len from
 * Content-Length (falls back to the bytes available). Returns 0 and leaves *body NULL if headers are incomplete. */
int nd_http_parse(const char *resp, size_t len, const char **body, size_t *body_len);
/* Ack parsing: accepts the JSON form {"ok":1,"ts":..,"r":[{"s":1,"k":0},...]} or the CSV form "k,c" per line
 * (fmt=csv; one line per request record, same order, then seq is filled from `seqs` if provided). Returns count or -1. */
int nd_parse_ack_json(const char *body, size_t len, nd_ack_t *out, int max);
int nd_parse_ack_csv(const char *body, size_t len, const uint32_t *seqs, nd_ack_t *out, int max);
/* History CSV: first line "sex,count", then "t,w,l,z,fl" per line, newest first. Returns rows, sets *sex. -1 on error. */
int nd_parse_history_csv(const char *body, size_t len, uint8_t *sex, nd_hist_t *out, int max);
/* Patient profile from the same history response (first line is now "sex,count,dob_yyyymmdd,name").
 * *dob = 0 and name = "" when the child is unknown or the server is an older version. `name` is always NUL-terminated
 * and truncated to name_cap-1 bytes. Returns 0 on success, -1 on malformed input (name_cap == 0 or NULL pointers too). */
int nd_parse_history_profile(const char *body, size_t len, uint32_t *dob, char *name, size_t name_cap);

/* --- rules --------------------------------------------------------------------------------- */
/* THE rule: remove a record from the SD queue ONLY when its ack is ok (0) or duplicate (1). */
static inline int nd_may_clear(const nd_ack_t *a) { return a->k == 0 || a->k == 1; }
/* A rejected record (k==2) will never be accepted as-is: move it to a "dead letter" file, do not retry forever. */
static inline int nd_is_permanent_reject(const nd_ack_t *a) { return a->k == 2 && a->c != 6; }
/* Retry delay: 1s,2s,4s ... capped at 60s. Add random jitter (0..delay/4) in the caller. */
uint32_t nd_backoff_ms(uint8_t attempt);
#endif
