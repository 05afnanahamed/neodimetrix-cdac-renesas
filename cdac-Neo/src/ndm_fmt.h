#ifndef NDM_FMT_H
#define NDM_FMT_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Lightweight zero-malloc, zero-stdio formatting helpers for ARIES Core 1.1.3
// (avoids newlib snprintf/vfprintf which pulls ~60KB + _malloc_r + soft-float)

struct NdmBufWriter {
    char*  buf;
    size_t cap;
    size_t len;

    void init(char* b, size_t c) {
        buf = b; cap = c; len = 0;
        if (cap > 0) buf[0] = '\0';
    }
    void putChar(char ch) {
        if (len + 1 < cap) {
            buf[len++] = ch;
            buf[len] = '\0';
        }
    }
    void putStr(const char* s, size_t maxChars = 255) {
        if (!s) return;
        size_t i = 0;
        while (s[i] && i < maxChars && len + 1 < cap) {
            buf[len++] = s[i++];
        }
        if (cap > 0) buf[len] = '\0';
    }
    void putUInt(uint32_t v, uint8_t minDigits = 1) {
        char tmp[12];
        uint8_t n = 0;
        do {
            tmp[n++] = (char)('0' + (v % 10));
            v /= 10;
        } while (v > 0 && n < sizeof(tmp));
        while (n < minDigits && n < sizeof(tmp)) tmp[n++] = '0';
        while (n > 0) putChar(tmp[--n]);
    }
    void putInt(int32_t v) {
        if (v < 0) {
            putChar('-');
            putUInt((uint32_t)(-(int64_t)v));
        } else {
            putUInt((uint32_t)v);
        }
    }
    void putHex(uint32_t v, uint8_t digits) {
        static const char HEX[] = "0123456789ABCDEF";
        for (int8_t i = (int8_t)digits - 1; i >= 0; i--) {
            putChar(HEX[(v >> (i * 4)) & 0xF]);
        }
    }
};

static inline float ndmParseFloat(const char* s, char** endPtr) {
    if (!s) return 0.0f;
    while (*s == ' ' || *s == '\t') s++;
    bool neg = false;
    if (*s == '-') { neg = true; s++; }
    else if (*s == '+') { s++; }
    float val = 0.0f;
    while (*s >= '0' && *s <= '9') {
        val = val * 10.0f + (float)(*s - '0');
        s++;
    }
    if (*s == '.') {
        s++;
        float scale = 0.1f;
        while (*s >= '0' && *s <= '9') {
            val += (float)(*s - '0') * scale;
            scale *= 0.1f;
            s++;
        }
    }
    if (endPtr) *endPtr = (char*)s;
    return neg ? -val : val;
}

#endif // NDM_FMT_H
