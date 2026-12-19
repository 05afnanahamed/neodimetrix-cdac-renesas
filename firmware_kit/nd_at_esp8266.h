/* Neo Dimetrix: REFERENCE ESP8266 (AT firmware) transport. No malloc, no libc networking, C99.
 * Sends one HTTP request over a TCP (or SSL) connection and collects the response from "+IPD,<len>:" frames.
 * Hardware-independent: you supply two functions (UART write, UART read with timeout).
 *
 * STATUS: tested on a PC against a FAKE ESP8266 modem written from the AT manual as understood by the authors
 * (firmware_kit/test_at_esp8266.c) talking to the real server. It has NOT been run on a real ESP8266:
 * VERIFY every command/response string and limit against the Espressif AT manual for the firmware version you flashed. */
#ifndef ND_AT_ESP8266_H
#define ND_AT_ESP8266_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int (*write)(const void *data, size_t len, void *ctx);                    /* write ALL bytes to the UART; return 0 on success */
    int (*read)(void *buf, size_t max, uint32_t timeout_ms, void *ctx);       /* read 1..max bytes; return 0 on timeout, <0 on error */
    void *ctx;
} nd_at_io_t;

#define ND_AT_OK            0
#define ND_AT_ERR_TIMEOUT  (-1)   /* no data / no expected token in time: KEEP the SD queue, retry with backoff */
#define ND_AT_ERR_CMD      (-2)   /* module answered ERROR / FAIL */
#define ND_AT_ERR_CONNECT  (-3)   /* TCP/SSL connection could not be opened */
#define ND_AT_ERR_SEND     (-4)   /* SEND FAIL */
#define ND_AT_ERR_OVERFLOW (-5)   /* response larger than the buffer */
#define ND_AT_ERR_IO       (-6)   /* UART error */

#ifndef ND_AT_SEND_CHUNK
#define ND_AT_SEND_CHUNK 1024     /* bytes per AT+CIPSEND call; the ESP8266 AT manual limits this (often 2048): VERIFY */
#endif

/* Basic bring-up: AT, ATE0 (echo off), AT+CIPMUX=0 (single connection). */
int nd_at_init(const nd_at_io_t *io);
/* AT+CWMODE=1 and AT+CWJAP="ssid","password" (2.4 GHz only). Can take ~10-20 s: pass a long timeout. */
int nd_at_join(const nd_at_io_t *io, const char *ssid, const char *password, uint32_t timeout_ms);
/* One request/response exchange. `req` is the COMPLETE HTTP request (headers + body, see nd_http_post()).
 * On success the response (status line, headers, body) is in resp[0..*resp_len) and ND_AT_OK is returned. */
int nd_at_http(const nd_at_io_t *io, const char *host, uint16_t port, int use_ssl,
               const void *req, size_t req_len, char *resp, size_t resp_cap, size_t *resp_len, uint32_t timeout_ms);
#endif
