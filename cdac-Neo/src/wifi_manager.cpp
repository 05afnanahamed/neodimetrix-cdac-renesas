#include "wifi_manager.h"
#include "../include/config.h"
#include "ndm_fmt.h"
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#define NDM_LINK_UART 2

static inline bool linkRxReady() {
    return (UART_REG(NDM_LINK_UART, UART_REG_LSR) & UART_LSR_DR) != 0;
}

static inline uint8_t linkRxGet() {
    return (uint8_t)(UART_REG(NDM_LINK_UART, UART_REG_DR) & 0xFF);
}

static inline void linkTxPut(uint8_t c) {
    while (!(UART_REG(NDM_LINK_UART, UART_REG_LSR) & UART_LSR_THRE)) {}
    UART_REG(NDM_LINK_UART, UART_REG_DR) = c;
}

static bool linkReadByte(uint8_t& out, uint32_t startMs, uint32_t timeoutMs) {
    while (!linkRxReady()) {
        if ((uint32_t)(millis() - startMs) >= timeoutMs) return false;
    }
    out = linkRxGet();
    return true;
}

static uint32_t parseNum(const char* s, int base) {
    uint32_t v = 0;
    for (; *s; s++) {
        int d = (*s >= '0' && *s <= '9') ? (*s - '0')
              : (*s >= 'A' && *s <= 'F') ? (*s - 'A' + 10)
              : (*s >= 'a' && *s <= 'f') ? (*s - 'a' + 10) : 99;
        if (d >= base) break;
        v = v * (uint32_t)base + (uint32_t)d;
    }
    return v;
}

static char* checkBridgeHeader(char* line) {
    char* s = strchr(line, '~');
    if (!s) return nullptr;
    s++;
    size_t n = strlen(s);
    if (n < 6 || s[n - 5] != ' ') return nullptr;
    uint16_t got = (uint16_t)parseNum(s + n - 4, 16);
    uint16_t exp = WifiManager::crc16Ccitt((const uint8_t*)s, n - 5);
    if (got != exp) return nullptr;
    s[n - 5] = '\0';
    return s;
}
#endif

uint16_t WifiManager::crc16Ccitt(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t b = 0; b < 8; b++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

bool WifiManager::transact(const char* cmd, const char* body, size_t bodyLen,
                           char* replyText, size_t replyTextCap,
                           char* respBody, size_t respBodyCap,
                           size_t& outRespLen, int& outStatus, uint32_t timeoutMs) {
    outRespLen = 0;
    outStatus = 0;
    if (replyText && replyTextCap > 0) replyText[0] = '\0';
    if (respBody && respBodyCap > 0) respBody[0] = '\0';

#ifdef ARDUINO
    uint32_t fid = ++_msgId;
    char out[201];
    NdmBufWriter w;
    w.init(out, sizeof(out));
    w.putUInt(fid);
    w.putChar(' ');
    w.putStr(cmd);
    if (body) {
        w.putChar(' ');
        w.putUInt((uint32_t)bodyLen);
        w.putChar(' ');
        w.putHex(crc16Ccitt((const uint8_t*)body, bodyLen), 4);
    }
    uint16_t hdrCrc = crc16Ccitt((const uint8_t*)out, w.len);
    w.putChar(' ');
    w.putHex(hdrCrc, 4);
    if (w.len == 0) return false;

    // Drain stale RX bytes right before sending, then enter tight RX loop immediately
    while (linkRxReady()) linkRxGet();
    linkTxPut('~');
    for (size_t i = 0; i < w.len; i++) linkTxPut((uint8_t)out[i]);
    linkTxPut('\n');
    for (size_t i = 0; body && i < bodyLen; i++) linkTxPut((uint8_t)body[i]);

    char hdr[201];
    uint32_t startMs = millis();
    for (;;) {
        size_t n = 0;
        uint8_t b = 0;
        for (;;) {
            if (!linkReadByte(b, startMs, timeoutMs)) {
                Serial.print("[ESP] "); Serial.print(cmd); Serial.println(" -> TIMEOUT");
                return false;
            }
            if (b == '\n') break;
            if (b != '\r' && n + 1 < sizeof(hdr)) hdr[n++] = (char)b;
        }
        hdr[n] = '\0';
        char* t = checkBridgeHeader(hdr);
        if (!t) continue;
        char* sp = strchr(t, ' ');
        if (!sp || parseNum(t, 10) != fid) continue;
        t = sp + 1;

        if (replyText && replyTextCap > 0) {
            strncpy(replyText, t, replyTextCap - 1);
            replyText[replyTextCap - 1] = '\0';
        }

        // Check for "OK <status> <len> <crc16>" carrying an HTTP body
        if (strncmp(t, "OK ", 3) == 0 && t[3] >= '0' && t[3] <= '9') {
            outStatus = (int)parseNum(t + 3, 10);
            char* a = strchr(t + 3, ' ');
            char* cpos = a ? strchr(a + 1, ' ') : nullptr;
            if (!cpos) return false;
            size_t len = (size_t)parseNum(a + 1, 10);
            uint16_t expBodyCrc = (uint16_t)parseNum(cpos + 1, 16);
            if (!respBody || len >= respBodyCap) {
                for (size_t i = 0; i < len; i++) {
                    if (!linkReadByte(b, startMs, timeoutMs)) break;
                }
                Serial.println("[ESP] HTTP body overflow");
                return false;
            }
            for (size_t i = 0; i < len; i++) {
                if (!linkReadByte(b, startMs, timeoutMs)) {
                    Serial.println("[ESP] HTTP body timeout");
                    return false;
                }
                respBody[i] = (char)b;
            }
            respBody[len] = '\0';
            outRespLen = len;
            if (crc16Ccitt((const uint8_t*)respBody, len) != expBodyCrc) {
                Serial.println("[ESP] HTTP body CRC mismatch");
                return false;
            }
            return true;
        }

        if (strncmp(t, "ERR", 3) == 0) {
            Serial.print("[ESP] "); Serial.print(cmd); Serial.print(" -> "); Serial.println(t);
            return false;
        }
        return true;
    }
#else
    (void)cmd; (void)body; (void)bodyLen; (void)replyText; (void)replyTextCap;
    (void)respBody; (void)respBodyCap; (void)timeoutMs;
    return false;
#endif
}

bool WifiManager::begin() {
#ifdef ARDUINO
    pinMode(PIN_ESP_EN, OUTPUT);
    digitalWrite(PIN_ESP_EN, HIGH);
    Serial2.begin(115200);
    delay(1500);
    while (linkRxReady()) linkRxGet();
    _bridgeReady = false;
    for (uint8_t i = 0; i < 3; i++) {
        if (pingBridge()) { _bridgeReady = true; break; }
        delay(200);
    }
    return _bridgeReady;
#else
    _bridgeReady = false;
    return false;
#endif
}

bool WifiManager::pingBridge() {
    char rep[64];
    size_t rlen = 0;
    int st = 0;
    if (!transact("HELLO", nullptr, 0, rep, sizeof(rep), nullptr, 0, rlen, st, NDM_HELLO_TIMEOUT_MS)) {
        return false;
    }
    return (strcmp(rep, "OK NDMBR 1") == 0);
}

bool WifiManager::connectWifi(const char* ssid, const char* pass, uint32_t timeoutMs) {
    if (!ssid || !ssid[0]) return false;
#ifdef ARDUINO
    Serial.print("[ESP] Joining SSID: "); Serial.println(ssid);
    char cmd[128];
    NdmBufWriter w;
    w.init(cmd, sizeof(cmd));
    w.putStr("WIFI\t");
    w.putStr(ssid);
    w.putChar('\t');
    w.putStr(pass ? pass : "");

    char rep[96];
    size_t rlen = 0;
    int st = 0;
    if (!transact(cmd, nullptr, 0, rep, sizeof(rep), nullptr, 0, rlen, st, 2000UL)) {
        _connected = false;
        return false;
    }

    uint32_t t0 = millis();
    _connected = false;
    while ((uint32_t)(millis() - t0) < timeoutMs) {
        if (transact("STAT", nullptr, 0, rep, sizeof(rep), nullptr, 0, rlen, st, 1000UL)) {
            if (strstr(rep, "wifi=1") != nullptr) {
                _connected = true;
                Serial.print("[ESP] "); Serial.println(rep);
                break;
            }
        }
        delay(500);
    }
    return _connected;
#else
    (void)pass; (void)timeoutMs;
    _connected = false;
    return false;
#endif
}

bool WifiManager::setBaseUrl(const char* host, uint16_t port, bool useTls) {
    if (!host || !host[0]) return false;
    char cmd[128];
    NdmBufWriter w;
    w.init(cmd, sizeof(cmd));
    w.putStr("BASE ");
    w.putStr(useTls ? "https://" : "http://");
    w.putStr(host);
    w.putChar(':');
    w.putUInt(port);

    char rep[64];
    size_t rlen = 0;
    int st = 0;
    return transact(cmd, nullptr, 0, rep, sizeof(rep), nullptr, 0, rlen, st, 2000UL);
}

bool WifiManager::setAuthToken(const char* token) {
    if (!token || !token[0]) return false;
    char cmd[160];
    NdmBufWriter w;
    w.init(cmd, sizeof(cmd));
    w.putStr("AUTH ");
    w.putStr(token);

    char rep[64];
    size_t rlen = 0;
    int st = 0;
    return transact(cmd, nullptr, 0, rep, sizeof(rep), nullptr, 0, rlen, st, 2000UL);
}

bool WifiManager::httpGet(const char* path, char* respBuf, size_t respCap,
                          size_t& outRespLen, int& outStatus, uint32_t timeoutMs) {
    if (!_connected || !path) return false;
    char cmd[160];
    NdmBufWriter w;
    w.init(cmd, sizeof(cmd));
    w.putStr("GET ");
    w.putStr(path);
    char rep[64];
    return transact(cmd, nullptr, 0, rep, sizeof(rep), respBuf, respCap, outRespLen, outStatus, timeoutMs);
}

bool WifiManager::httpPost(const char* path, const char* body, size_t bodyLen,
                           char* respBuf, size_t respCap,
                           size_t& outRespLen, int& outStatus, uint32_t timeoutMs) {
    if (!_connected || !path || !body) return false;
    char cmd[160];
    NdmBufWriter w;
    w.init(cmd, sizeof(cmd));
    w.putStr("POST ");
    w.putStr(path);
    char rep[64];
    return transact(cmd, body, bodyLen, rep, sizeof(rep), respBuf, respCap, outRespLen, outStatus, timeoutMs);
}
