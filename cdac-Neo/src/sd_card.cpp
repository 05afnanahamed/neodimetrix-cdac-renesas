#include "sd_card.h"
#include "../include/config.h"
#include <string.h>
#include "ndm_fmt.h"
#include <stdlib.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
// ARIES Core 1.1.3 requirement: sketches including SD.h MUST define SPIClass SPI(1);
SPIClass SPI(1);
#endif

#ifdef ARDUINO
static int ndmFileReadAll(File& f, char* buf, size_t maxLen) {
    size_t n = 0;
    while (f.available() && n < maxLen) {
        int c = f.read();
        if (c < 0) break;
        buf[n++] = (char)c;
    }
    return (int)n;
}
static int ndmFileReadLine(File& f, char* buf, size_t maxLen) {
    size_t n = 0;
    while (f.available() && n < maxLen) {
        int c = f.read();
        if (c < 0 || c == '\n') break;
        buf[n++] = (char)c;
    }
    return (int)n;
}
#endif

uint32_t SdCardManager::crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFUL;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++) {
            crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
        }
    }
    return ~crc;
}

void SdCardManager::sanitizeBcnForPath(const char* bcn, char* out, size_t cap) {
    if (!bcn || !out || cap < 2) return;
    size_t i = 0;
    for (; bcn[i] && i + 1 < cap; i++) {
        char c = bcn[i];
        if (c == '/' || c == '\\' || c == ':' || c == ' ') c = '_';
        out[i] = c;
    }
    out[i] = '\0';
}

// Strict 8.3 folder helper for Arduino SD 1.2.4 (max 8-char directory names)
static void makePatientDir(const char* bcn, char* out, size_t cap) {
    char safe[NDM_BCN_MAX_LEN];
    SdCardManager::sanitizeBcnForPath(bcn, safe, sizeof(safe));
    char tag[9];
    size_t slen = strlen(safe);
    if (slen <= 8) {
        strncpy(tag, safe, 8);
        tag[8] = '\0';
    } else {
        uint32_t h = SdCardManager::crc32((const uint8_t*)safe, slen);
        NdmBufWriter wt; wt.init(tag, sizeof(tag));
        for (uint8_t i = 0; i < 4 && safe[i]; i++) wt.putChar(safe[i]);
        wt.putHex((uint16_t)(h & 0xFFFF), 4);
    }
    NdmBufWriter w; w.init(out, cap);
    w.putStr("/NDM/PAT/");
    w.putStr(tag);
}

bool SdCardManager::begin() {
#ifdef ARDUINO
    if (!SD.begin(PIN_SD_CS)) {
        _available = false;
        return false;
    }
    _available = true;
    ensureDirs();
    loadSeqState();
    return true;
#else
    _available = false;
    return false;
#endif
}

void SdCardManager::ensureDirs() {
#ifdef ARDUINO
    const char* dirs[] = {
        "/NDM",
        "/NDM/PAT",
        "/NDM/PEND",
        "/NDM/SYNC",
        "/NDM/WHO",
        "/NDM/LOGS"
    };
    for (uint8_t i = 0; i < 6; i++) {
        if (!SD.exists(dirs[i])) SD.mkdir(dirs[i]);
    }
#endif
}

bool SdCardManager::loadSeqState() {
#ifdef ARDUINO
    if (!_available) return false;
    File f = SD.open("/NDM/seq.txt", FILE_READ);
    if (!f) {
        _seq = 1;
        _ep = (uint16_t)((millis() ^ 0xA55A) & 0xFFFF);
        saveSeqState();
        return true;
    }
    char buf[48];
    int n = ndmFileReadAll(f, buf, sizeof(buf) - 1);
    f.close();
    buf[n > 0 ? n : 0] = '\0';
    unsigned long s = 1, e = 0;
    char* comma = strchr(buf, ',');
    if (comma) {
        *comma = '\0';
        s = strtoul(buf, NULL, 10);
        e = strtoul(comma + 1, NULL, 10);
    }
    _seq = (s > 0) ? (uint32_t)s : 1;
    _ep  = (uint16_t)e;
    return true;
#else
    return false;
#endif
}

bool SdCardManager::saveSeqState() {
#ifdef ARDUINO
    if (!_available) return false;
    if (SD.exists("/NDM/seq.txt")) SD.remove("/NDM/seq.txt");
    File f = SD.open("/NDM/seq.txt", FILE_WRITE);
    if (!f) return false;
    char buf[32];
    NdmBufWriter w; w.init(buf, sizeof(buf)); w.putUInt(_seq); w.putChar(','); w.putUInt(_ep); w.putChar('\n');
    f.print(buf);
    f.close();
    return true;
#else
    return false;
#endif
}

uint32_t SdCardManager::allocateNextSeq(uint16_t& outEp) {
    uint32_t cur = _seq++;
    outEp = _ep;
    saveSeqState(); // Persist BEFORE queueing (Rule 2)
    return cur;
}

bool SdCardManager::loadConfig(NdmConfig& cfg) {
    strncpy(cfg.devCode,   NDM_DEVICE_CODE,       sizeof(cfg.devCode) - 1);
    strncpy(cfg.wifiSsid,  NDM_DEFAULT_WIFI_SSID, sizeof(cfg.wifiSsid) - 1);
    strncpy(cfg.wifiPass,  NDM_DEFAULT_WIFI_PASS, sizeof(cfg.wifiPass) - 1);
    strncpy(cfg.apiHost,   NDM_DEFAULT_API_HOST,  sizeof(cfg.apiHost) - 1);
    cfg.apiPort = NDM_DEFAULT_API_PORT;
    cfg.useTls  = NDM_DEFAULT_USE_TLS;
    strncpy(cfg.apiToken,  NDM_DEFAULT_API_TOKEN, sizeof(cfg.apiToken) - 1);

#ifdef ARDUINO
    if (!_available) return false;
    File f = SD.open("/NDM/cfg.txt", FILE_READ);
    if (!f) f = SD.open("/config.txt", FILE_READ);
    if (!f) return false;
    char line[128];
    while (f.available()) {
        int len = ndmFileReadLine(f, line, sizeof(line) - 1);
        line[len] = '\0';
        if (len > 0 && line[len - 1] == '\r') line[len - 1] = '\0';
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char* k = line;
        const char* v = eq + 1;
        if (strcmp(k, "DEV") == 0)       strncpy(cfg.devCode,  v, sizeof(cfg.devCode) - 1);
        else if (strcmp(k, "SSID") == 0) strncpy(cfg.wifiSsid, v, sizeof(cfg.wifiSsid) - 1);
        else if (strcmp(k, "PASS") == 0) strncpy(cfg.wifiPass, v, sizeof(cfg.wifiPass) - 1);
        else if (strcmp(k, "HOST") == 0) strncpy(cfg.apiHost,  v, sizeof(cfg.apiHost) - 1);
        else if (strcmp(k, "PORT") == 0) cfg.apiPort = (uint16_t)atoi(v);
        else if (strcmp(k, "TLS") == 0)  cfg.useTls  = (uint8_t)atoi(v);
        else if (strcmp(k, "TOKEN") == 0)strncpy(cfg.apiToken, v, sizeof(cfg.apiToken) - 1);
    }
    f.close();
    return true;
#else
    return false;
#endif
}

bool SdCardManager::saveCalibration(int32_t zeroOffset, const LoadCellCalTable& cal) {
#ifdef ARDUINO
    if (!_available) return false;
    if (SD.exists("/NDM/cal.txt")) SD.remove("/NDM/cal.txt");
    File f = SD.open("/NDM/cal.txt", FILE_WRITE);
    if (!f) return false;
    char line[48];
    NdmBufWriter w; w.init(line, sizeof(line)); w.putInt(zeroOffset); w.putChar(','); w.putUInt(cal.count); w.putChar('\n');
    f.print(line);
    for (uint8_t i = 0; i < cal.count; i++) {
        NdmBufWriter w2; w2.init(line, sizeof(line)); w2.putInt(cal.counts[i]); w2.putChar(','); w2.putInt((int32_t)(cal.grams[i] * 10.0f)); w2.putChar('\n');
        f.print(line);
    }
    f.close();
    return true;
#else
    (void)zeroOffset; (void)cal;
    return false;
#endif
}

bool SdCardManager::loadCalibration(int32_t& zeroOffset, LoadCellCalTable& cal) {
#ifdef ARDUINO
    if (!_available) return false;
    File f = SD.open("/NDM/cal.txt", FILE_READ);
    if (!f) return false;
    char line[48];
    int len = ndmFileReadLine(f, line, sizeof(line) - 1);
    line[len] = '\0';
    char* comma = strchr(line, ',');
    if (!comma) { f.close(); return false; }
    *comma = '\0';
    zeroOffset = strtol(line, NULL, 10);
    uint8_t cnt = (uint8_t)atoi(comma + 1);
    if (cnt > NDM_CAL_MAX_PTS) cnt = NDM_CAL_MAX_PTS;
    cal.count = 0;
    for (uint8_t i = 0; i < cnt && f.available(); i++) {
        len = ndmFileReadLine(f, line, sizeof(line) - 1);
        line[len] = '\0';
        comma = strchr(line, ',');
        if (!comma) continue;
        *comma = '\0';
        cal.counts[cal.count] = strtol(line, NULL, 10);
        cal.grams[cal.count]  = (float)strtol(comma + 1, NULL, 10) / 10.0f;
        cal.count++;
    }
    f.close();
    return cal.count >= 2;
#else
    (void)zeroOffset; (void)cal;
    return false;
#endif
}

bool SdCardManager::patientExists(const char* bcn) {
#ifdef ARDUINO
    if (!_available || !bcn) return false;
    char dir[40];
    makePatientDir(bcn, dir, sizeof(dir));
    char path[64];
    NdmBufWriter w; w.init(path, sizeof(path)); w.putStr(dir); w.putStr("/prof.jsn");
    return SD.exists(path);
#else
    (void)bcn;
    return false;
#endif
}

bool SdCardManager::savePatientProfile(const NdmPatient& p) {
#ifdef ARDUINO
    if (!_available) return false;
    char dir[40];
    makePatientDir(p.bcn, dir, sizeof(dir));
    if (!SD.exists(dir)) SD.mkdir(dir);

    char path[64];
    NdmBufWriter wp; wp.init(path, sizeof(path)); wp.putStr(dir); wp.putStr("/prof.jsn");
    if (SD.exists(path)) SD.remove(path);
    File f = SD.open(path, FILE_WRITE);
    if (!f) return false;
    char json[192];
    NdmBufWriter wj; wj.init(json, sizeof(json)); wj.putStr("{\"bcn\":\""); wj.putStr(p.bcn); wj.putStr("\",\"name\":\""); wj.putStr(p.name); wj.putStr("\",\"sex\":"); wj.putUInt(p.sex); wj.putStr(",\"dob\":\""); wj.putUInt(p.dobYear, 4); wj.putChar('-'); wj.putUInt(p.dobMonth, 2); wj.putChar('-'); wj.putUInt(p.dobDay, 2); wj.putStr("\",\"synced\":"); wj.putUInt(p.syncedToCloud ? 1 : 0); wj.putStr("}\n");
    f.print(json);
    f.close();
    return true;
#else
    (void)p;
    return false;
#endif
}

bool SdCardManager::loadPatientProfile(const char* bcn, NdmPatient& p) {
    memset(&p, 0, sizeof(p));
    strncpy(p.bcn, bcn, sizeof(p.bcn) - 1);
#ifdef ARDUINO
    if (!_available) return false;
    char dir[40];
    makePatientDir(bcn, dir, sizeof(dir));
    char path[64];
    NdmBufWriter w; w.init(path, sizeof(path)); w.putStr(dir); w.putStr("/prof.jsn");
    File f = SD.open(path, FILE_READ);
    if (!f) return false;
    char buf[200];
    int n = ndmFileReadAll(f, buf, sizeof(buf) - 1);
    f.close();
    buf[n > 0 ? n : 0] = '\0';

    // Hand-parse flat JSON fields (no sscanf, no ArduinoJson/malloc)
    auto extractStr = [&](const char* key, char* dst, size_t cap) {
        const char* pos = strstr(buf, key);
        if (!pos) return;
        pos += strlen(key);
        const char* end = strchr(pos, '"');
        if (!end) return;
        size_t len = (size_t)(end - pos);
        if (len >= cap) len = cap - 1;
        memcpy(dst, pos, len);
        dst[len] = '\0';
    };
    extractStr("\"name\":\"", p.name, sizeof(p.name));
    const char* sexPos = strstr(buf, "\"sex\":");
    if (sexPos) p.sex = (uint8_t)atoi(sexPos + 6);
    char dob[12] = {0};
    extractStr("\"dob\":\"", dob, sizeof(dob));
    if (strlen(dob) == 10) {
        p.dobYear  = (uint16_t)atoi(dob);
        p.dobMonth = (uint8_t)atoi(dob + 5);
        p.dobDay   = (uint8_t)atoi(dob + 8);
    }
    p.registeredLocally = true;
    return true;
#else
    return false;
#endif
}

bool SdCardManager::appendAssessment(const NdmAssessmentRecord& rec) {
#ifdef ARDUINO
    if (!_available) return false;
    char dir[40];
    makePatientDir(rec.bcn, dir, sizeof(dir));
    if (!SD.exists(dir)) SD.mkdir(dir);

    // 1. Append to longitudinal hist.csv (never overwrite)
    char csvPath[64];
    NdmBufWriter wc; wc.init(csvPath, sizeof(csvPath)); wc.putStr(dir); wc.putStr("/hist.csv");
    File f = SD.open(csvPath, FILE_WRITE);
    if (!f) return false;
    char line[128];
    NdmBufWriter wl; wl.init(line, sizeof(line)); wl.putUInt(rec.seq); wl.putChar(','); wl.putUInt(rec.t_utc); wl.putChar(','); wl.putUInt(rec.weight_g); wl.putChar(','); wl.putUInt(rec.length_mm); wl.putChar(','); wl.putInt(rec.z.whz_x100); wl.putChar(','); wl.putInt(rec.z.waz_x100); wl.putChar(','); wl.putInt(rec.z.haz_x100); wl.putChar(','); wl.putUInt(rec.flags); wl.putChar('\n');
    f.print(line);
    f.close();

    // 2. Append to recs.jsn (JSONL format)
    char jsonPath[64];
    NdmBufWriter wjp; wjp.init(jsonPath, sizeof(jsonPath)); wjp.putStr(dir); wjp.putStr("/recs.jsn");
    File jf = SD.open(jsonPath, FILE_WRITE);
    if (jf) {
        char jline[240];
        NdmBufWriter wjl; wjl.init(jline, sizeof(jline)); wjl.putStr("{\"seq\":"); wjl.putUInt(rec.seq); wjl.putStr(",\"w\":"); wjl.putUInt(rec.weight_g); wjl.putStr(",\"l\":"); wjl.putUInt(rec.length_mm); wjl.putStr(",\"whz\":"); wjl.putInt(rec.z.whz_x100); wjl.putStr(",\"alert\":"); wjl.putUInt(rec.trend.alertLevel); wjl.putStr("}\n");
        jf.print(jline);
        jf.close();
    }
    return true;
#else
    (void)rec;
    return false;
#endif
}

uint8_t SdCardManager::loadPatientHistory(const char* bcn, NdmHistoryPoint* outNewestFirst, uint8_t maxPts) {
    if (!bcn || !outNewestFirst || maxPts == 0) return 0;
#ifdef ARDUINO
    if (!_available) return 0;
    char dir[40];
    makePatientDir(bcn, dir, sizeof(dir));
    char csvPath[64];
    NdmBufWriter w; w.init(csvPath, sizeof(csvPath)); w.putStr(dir); w.putStr("/hist.csv");
    File f = SD.open(csvPath, FILE_READ);
    if (!f) return 0;

    // Read all rows into a small ring buffer (chronological), then reverse to newest-first
    NdmHistoryPoint ring[NDM_MAX_HISTORY];
    uint8_t total = 0;
    char line[128];
    while (f.available()) {
        int len = ndmFileReadLine(f, line, sizeof(line) - 1);
        line[len] = '\0';
        if (len < 5) continue;
        // Format: seq,t_utc,w_g,l_mm,whz_x100,waz_x100,haz_x100,flags
        char* p = line;
        strtoul(p, &p, 10); if (*p != ',') continue; p++;
        uint32_t t = strtoul(p, &p, 10); if (*p != ',') continue; p++;
        uint16_t w = (uint16_t)strtoul(p, &p, 10); if (*p != ',') continue; p++;
        uint16_t l = (uint16_t)strtoul(p, &p, 10); if (*p != ',') continue; p++;
        int16_t whz = (int16_t)strtol(p, &p, 10); if (*p != ',') continue; p++;
        strtol(p, &p, 10); if (*p != ',') continue; p++; // waz
        strtol(p, &p, 10); if (*p != ',') continue; p++; // haz
        uint16_t fl = (uint16_t)strtoul(p, &p, 10);

        NdmHistoryPoint pt = {t, w, l, whz, fl};
        ring[total % NDM_MAX_HISTORY] = pt;
        total++;
    }
    f.close();

    uint8_t count = (total < maxPts) ? total : maxPts;
    if (count > NDM_MAX_HISTORY) count = NDM_MAX_HISTORY;
    for (uint8_t i = 0; i < count; i++) {
        uint8_t idx = (uint8_t)((total - 1 - i) % NDM_MAX_HISTORY);
        outNewestFirst[i] = ring[idx];
    }
    return count;
#else
    return 0;
#endif
}

bool SdCardManager::cacheCloudHistory(const char* bcn, uint8_t sex, uint32_t dob_yyyymmdd, const char* name, const NdmHistoryPoint* pts, uint8_t count) {
#ifdef ARDUINO
    if (!_available || !bcn) return false;
    NdmPatient p;
    if (!loadPatientProfile(bcn, p)) {
        memset(&p, 0, sizeof(p));
        strncpy(p.bcn, bcn, sizeof(p.bcn) - 1);
        if (name && name[0]) { strncpy(p.name, name, sizeof(p.name) - 1); } else { strcpy(p.name, "/"); }
        p.sex = sex;
        if (dob_yyyymmdd >= 19900101UL) {
            p.dobYear = (uint16_t)(dob_yyyymmdd / 10000UL);
            p.dobMonth = (uint8_t)((dob_yyyymmdd / 100UL) % 100UL);
            p.dobDay = (uint8_t)(dob_yyyymmdd % 100UL);
        }
        p.syncedToCloud = true;
        savePatientProfile(p);
    }
    char dir[40];
    makePatientDir(bcn, dir, sizeof(dir));
    if (!SD.exists(dir)) SD.mkdir(dir);
    char csvPath[64];
    NdmBufWriter w; w.init(csvPath, sizeof(csvPath)); w.putStr(dir); w.putStr("/hist.csv");
    if (SD.exists(csvPath)) SD.remove(csvPath);
    File f = SD.open(csvPath, FILE_WRITE);
    if (!f) return false;
    // Write chronological order (reverse of newest-first)
    for (int8_t i = (int8_t)count - 1; i >= 0; i--) {
        char line[96];
        NdmBufWriter wl; wl.init(line, sizeof(line)); wl.putStr("0,"); wl.putUInt(pts[i].t_utc); wl.putChar(','); wl.putUInt(pts[i].weight_g); wl.putChar(','); wl.putUInt(pts[i].length_mm); wl.putChar(','); wl.putInt(pts[i].z_x100); wl.putStr(",-32768,-32768,"); wl.putUInt(pts[i].flags); wl.putChar('\n');
        f.print(line);
    }
    f.close();
    return true;
#else
    (void)bcn; (void)sex; (void)pts; (void)count;
    return false;
#endif
}

bool SdCardManager::enqueuePending(const NdmAssessmentRecord& rec) {
#ifdef ARDUINO
    if (!_available) return false;
    char body[160];
    NdmBufWriter wb; wb.init(body, sizeof(body)); wb.putUInt(rec.seq); wb.putChar(','); wb.putUInt(rec.ep); wb.putChar(','); wb.putStr(rec.bcn); wb.putChar(','); wb.putUInt(rec.sex); wb.putChar(','); wb.putUInt(rec.weight_g); wb.putChar(','); wb.putUInt(rec.length_mm); wb.putChar(','); wb.putUInt(rec.mode); wb.putChar(','); wb.putInt(rec.z.whz_x100); wb.putChar(','); wb.putUInt(rec.flags); wb.putChar(','); wb.putUInt(rec.t_utc); wb.putChar(','); wb.putUInt(rec.tq); wb.putChar(','); wb.putUInt(rec.m_ms); wb.putChar(','); wb.putUInt(rec.dob_yyyymmdd); wb.putChar(','); wb.putStr(rec.name);
    uint32_t c = crc32((const uint8_t*)body, strlen(body));
    File f = SD.open("/NDM/PEND/queue.csv", FILE_WRITE);
    if (!f) return false;
    f.print(body);
    f.print(",");
    char crcHex[12];
    NdmBufWriter wh; wh.init(crcHex, sizeof(crcHex)); wh.putHex(c, 8); wh.putChar('\n');
    f.print(crcHex);
    f.close();
    return true;
#else
    (void)rec;
    return false;
#endif
}

static uint32_t readCursorLine() {
#ifdef ARDUINO
    File cf = SD.open("/NDM/PEND/cur.txt", FILE_READ);
    if (!cf) return 0;
    char buf[20];
    int n = ndmFileReadAll(cf, buf, sizeof(buf) - 1);
    cf.close();
    buf[n > 0 ? n : 0] = '\0';
    return (uint32_t)strtoul(buf, NULL, 10);
#else
    return 0;
#endif
}

static void writeCursorLine(uint32_t lineIdx) {
#ifdef ARDUINO
    if (SD.exists("/NDM/PEND/cur.txt")) {
        SD.remove("/NDM/PEND/cur.txt");
    }
    File cf = SD.open("/NDM/PEND/cur.txt", FILE_WRITE);
    if (cf) {
        char buf[16];
        NdmBufWriter w; w.init(buf, sizeof(buf)); w.putUInt(lineIdx); w.putChar('\n');
        cf.print(buf);
        cf.close();
    }
#else
    (void)lineIdx;
#endif
}

uint16_t SdCardManager::getPendingCount() {
#ifdef ARDUINO
    if (!_available) return 0;
    File f = SD.open("/NDM/PEND/queue.csv", FILE_READ);
    if (!f) return 0;
    uint32_t cursor = readCursorLine();
    uint32_t lines = 0;
    char buf[192];
    while (f.available()) {
        int len = ndmFileReadLine(f, buf, sizeof(buf) - 1);
        if (len > 5) lines++;
    }
    f.close();
    return (lines > cursor) ? (uint16_t)(lines - cursor) : 0;
#else
    return 0;
#endif
}

uint8_t SdCardManager::peekPendingBatch(NdmAssessmentRecord* outBatch, uint8_t maxItems) {
#ifdef ARDUINO
    if (!_available || !outBatch || maxItems == 0) return 0;
    File f = SD.open("/NDM/PEND/queue.csv", FILE_READ);
    if (!f) return 0;
    uint32_t cursor = readCursorLine();
    uint32_t idx = 0;
    uint8_t got = 0;
    char line[192];
    while (f.available() && got < maxItems) {
        int len = ndmFileReadLine(f, line, sizeof(line) - 1);
        line[len] = '\0';
        if (len < 5) continue;
        if (idx++ < cursor) continue;

        char* lastComma = strrchr(line, ',');
        if (!lastComma) continue;
        *lastComma = '\0';
        uint32_t expectedCrc = strtoul(lastComma + 1, NULL, 16);
        uint32_t actualCrc = crc32((const uint8_t*)line, strlen(line));
        if (expectedCrc != actualCrc) continue; // Corrupted line

        NdmAssessmentRecord& r = outBatch[got];
        memset(&r, 0, sizeof(r));
        char* p = line;
        r.seq       = strtoul(p, &p, 10); p++;
        r.ep        = (uint16_t)strtoul(p, &p, 10); p++;
        char* c2    = strchr(p, ','); if (!c2) continue;
        size_t blen = (size_t)(c2 - p);
        if (blen >= sizeof(r.bcn)) blen = sizeof(r.bcn) - 1;
        memcpy(r.bcn, p, blen); r.bcn[blen] = '\0';
        p = c2 + 1;
        r.sex       = (uint8_t)strtoul(p, &p, 10); p++;
        r.weight_g  = (uint16_t)strtoul(p, &p, 10); p++;
        r.length_mm = (uint16_t)strtoul(p, &p, 10); p++;
        r.mode      = (uint8_t)strtoul(p, &p, 10); p++;
        r.z.whz_x100= (int16_t)strtol(p, &p, 10); p++;
        r.flags     = (uint16_t)strtoul(p, &p, 10); p++;
        r.t_utc     = strtoul(p, &p, 10); p++;
        r.tq        = (uint8_t)strtoul(p, &p, 10); p++;
        r.m_ms      = strtoul(p, &p, 10);
        if (*p == ',') {
            p++;
            r.dob_yyyymmdd = strtoul(p, &p, 10);
            if (*p == ',') {
                p++;
                size_t nl = strlen(p);
                if (nl >= sizeof(r.name)) nl = sizeof(r.name) - 1;
                memcpy(r.name, p, nl); r.name[nl] = '\0';
            }
        }
        r.temp_x10  = 32767;
        got++;
    }
    f.close();
    return got;
#else
    (void)outBatch; (void)maxItems;
    return 0;
#endif
}

bool SdCardManager::advanceQueueCursor(uint8_t ackedCount, const uint8_t* ackCodes, const uint8_t* reasons) {
#ifdef ARDUINO
    if (!_available) return false;
    uint32_t cursor = readCursorLine();
    uint32_t advance = 0;
    for (uint8_t i = 0; i < ackedCount; i++) {
        // Clear ONLY on 0 (stored) or 1 (duplicate), or permanent reject (2, c!=6) -> dead-letter
        if (ackCodes[i] == 0 || ackCodes[i] == 1) {
            advance++;
        } else if (ackCodes[i] == 2 && reasons[i] != 6) {
            File dl = SD.open("/NDM/PEND/dead.csv", FILE_WRITE);
            if (dl) {
                char msg[48];
                NdmBufWriter wm; wm.init(msg, sizeof(msg)); wm.putStr("cursor="); wm.putUInt(cursor + i); wm.putStr(",reason="); wm.putUInt(reasons[i]); wm.putChar('\n');
                dl.print(msg);
                dl.close();
            }
            advance++;
        } else {
            break; // Transient error (e.g. c==6): stop advancing, retry later
        }
    }
    if (advance > 0) writeCursorLine(cursor + advance);
    return advance > 0;
#else
    (void)ackedCount; (void)ackCodes; (void)reasons;
    return false;
#endif
}

void SdCardManager::logEvent(const char* tag, const char* msg) {
#ifdef ARDUINO
    if (!_available) return;
    File f = SD.open("/NDM/LOGS/sys.log", FILE_WRITE);
    if (!f) return;
    char line[128];
    NdmBufWriter w; w.init(line, sizeof(line)); w.putUInt(millis()); w.putStr(",["); w.putStr(tag ? tag : "SYS"); w.putStr("],"); w.putStr(msg ? msg : ""); w.putChar('\n');
    f.print(line);
    f.close();
#else
    (void)tag; (void)msg;
#endif
}


