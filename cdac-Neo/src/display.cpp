#include "display.h"
#include "../include/config.h"
#include <string.h>
#include "ndm_fmt.h"

#ifdef ARDUINO
#include "i2c_bus.h"
#endif

// Compact 5x7 ASCII font (0x20..0x7E), 5 bytes per glyph
static const uint8_t FONT5X7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x00,0x00,0x5F,0x00,0x00}, // '!'
    {0x00,0x07,0x00,0x07,0x00}, // '"'
    {0x14,0x7F,0x14,0x7F,0x14}, // '#'
    {0x24,0x2A,0x7F,0x2A,0x12}, // '$'
    {0x23,0x13,0x08,0x64,0x62}, // '%'
    {0x36,0x49,0x55,0x22,0x50}, // '&'
    {0x00,0x05,0x03,0x00,0x00}, // '''
    {0x00,0x1C,0x22,0x41,0x00}, // '('
    {0x00,0x41,0x22,0x1C,0x00}, // ')'
    {0x14,0x08,0x3E,0x08,0x14}, // '*'
    {0x08,0x08,0x3E,0x08,0x08}, // '+'
    {0x00,0x50,0x30,0x00,0x00}, // ','
    {0x08,0x08,0x08,0x08,0x08}, // '-'
    {0x00,0x60,0x60,0x00,0x00}, // '.'
    {0x20,0x10,0x08,0x04,0x02}, // '/'
    {0x3E,0x51,0x49,0x45,0x3E}, // '0'
    {0x00,0x42,0x7F,0x40,0x00}, // '1'
    {0x42,0x61,0x51,0x49,0x46}, // '2'
    {0x21,0x41,0x45,0x4B,0x31}, // '3'
    {0x18,0x14,0x12,0x7F,0x10}, // '4'
    {0x27,0x45,0x45,0x45,0x39}, // '5'
    {0x3C,0x4A,0x49,0x49,0x30}, // '6'
    {0x01,0x71,0x09,0x05,0x03}, // '7'
    {0x36,0x49,0x49,0x49,0x36}, // '8'
    {0x06,0x49,0x49,0x29,0x1E}, // '9'
    {0x00,0x36,0x36,0x00,0x00}, // ':'
    {0x00,0x56,0x36,0x00,0x00}, // ';'
    {0x08,0x14,0x22,0x41,0x00}, // '<'
    {0x14,0x14,0x14,0x14,0x14}, // '='
    {0x00,0x41,0x22,0x14,0x08}, // '>'
    {0x02,0x01,0x51,0x09,0x06}, // '?'
    {0x32,0x49,0x79,0x41,0x3E}, // '@'
    {0x7E,0x11,0x11,0x11,0x7E}, // 'A'
    {0x7F,0x49,0x49,0x49,0x36}, // 'B'
    {0x3E,0x41,0x41,0x41,0x22}, // 'C'
    {0x7F,0x41,0x41,0x22,0x1C}, // 'D'
    {0x7F,0x49,0x49,0x49,0x41}, // 'E'
    {0x7F,0x09,0x09,0x09,0x01}, // 'F'
    {0x3E,0x41,0x49,0x49,0x7A}, // 'G'
    {0x7F,0x08,0x08,0x08,0x7F}, // 'H'
    {0x00,0x41,0x7F,0x41,0x00}, // 'I'
    {0x20,0x40,0x41,0x3F,0x01}, // 'J'
    {0x7F,0x08,0x14,0x22,0x41}, // 'K'
    {0x7F,0x40,0x40,0x40,0x40}, // 'L'
    {0x7F,0x02,0x0C,0x02,0x7F}, // 'M'
    {0x7F,0x04,0x08,0x10,0x7F}, // 'N'
    {0x3E,0x41,0x41,0x41,0x3E}, // 'O'
    {0x7F,0x09,0x09,0x09,0x06}, // 'P'
    {0x3E,0x41,0x51,0x21,0x5E}, // 'Q'
    {0x7F,0x09,0x19,0x29,0x46}, // 'R'
    {0x46,0x49,0x49,0x49,0x31}, // 'S'
    {0x01,0x01,0x7F,0x01,0x01}, // 'T'
    {0x3F,0x40,0x40,0x40,0x3F}, // 'U'
    {0x1F,0x20,0x40,0x20,0x1F}, // 'V'
    {0x3F,0x40,0x38,0x40,0x3F}, // 'W'
    {0x63,0x14,0x08,0x14,0x63}, // 'X'
    {0x07,0x08,0x70,0x08,0x07}, // 'Y'
    {0x61,0x51,0x49,0x45,0x43}, // 'Z'
    {0x00,0x7F,0x41,0x41,0x00}, // '['
    {0x02,0x04,0x08,0x10,0x20}, // '\'
    {0x00,0x41,0x41,0x7F,0x00}, // ']'
    {0x04,0x02,0x01,0x02,0x04}, // '^'
    {0x40,0x40,0x40,0x40,0x40}, // '_'
    {0x00,0x01,0x02,0x04,0x00}, // '`'
    {0x20,0x54,0x54,0x54,0x78}, // 'a'
    {0x7F,0x48,0x44,0x44,0x38}, // 'b'
    {0x38,0x44,0x44,0x44,0x20}, // 'c'
    {0x38,0x44,0x44,0x48,0x7F}, // 'd'
    {0x38,0x54,0x54,0x54,0x18}, // 'e'
    {0x08,0x7E,0x09,0x01,0x02}, // 'f'
    {0x0C,0x52,0x52,0x52,0x3E}, // 'g'
    {0x7F,0x08,0x04,0x04,0x78}, // 'h'
    {0x00,0x44,0x7D,0x40,0x00}, // 'i'
    {0x20,0x40,0x44,0x3D,0x00}, // 'j'
    {0x7F,0x10,0x28,0x44,0x00}, // 'k'
    {0x00,0x41,0x7F,0x40,0x00}, // 'l'
    {0x7C,0x04,0x18,0x04,0x78}, // 'm'
    {0x7C,0x08,0x04,0x04,0x78}, // 'n'
    {0x38,0x44,0x44,0x44,0x38}, // 'o'
    {0x7C,0x14,0x14,0x14,0x08}, // 'p'
    {0x08,0x14,0x14,0x18,0x7C}, // 'q'
    {0x7C,0x08,0x04,0x04,0x08}, // 'r'
    {0x48,0x54,0x54,0x54,0x20}, // 's'
    {0x04,0x3F,0x44,0x40,0x20}, // 't'
    {0x3C,0x40,0x40,0x20,0x7C}, // 'u'
    {0x1C,0x20,0x40,0x20,0x1C}, // 'v'
    {0x3C,0x40,0x30,0x40,0x3C}, // 'w'
    {0x44,0x28,0x10,0x28,0x44}, // 'x'
    {0x0C,0x50,0x50,0x50,0x3C}, // 'y'
    {0x44,0x64,0x54,0x4C,0x44}  // 'z'
};

static void fmtFixed2(int32_t x100, char* out, size_t cap, bool showSign) {
    if (cap < 8) return;
    bool neg = (x100 < 0);
    int32_t v = neg ? -x100 : x100;
    int32_t whole = v / 100;
    int32_t frac  = v % 100;
    size_t idx = 0;
    if (neg) out[idx++] = '-';
    else if (showSign) out[idx++] = '+';
    NdmBufWriter w; w.init(out + idx, cap - idx); w.putInt(whole); w.putChar('.'); w.putUInt((uint32_t)frac, 2);
}

bool DisplayManager::sendCmd(uint8_t cmd) {
#ifdef ARDUINO
    uint8_t pkt[2] = {0x00, cmd};
    return ndmI2cWriteBytes(I2C0bus, I2C_ADDR_OLED, pkt, 2);
#else
    (void)cmd;
    return false;
#endif
}

bool DisplayManager::begin() {
    clear();
#ifdef ARDUINO
    if (!ndmI2cProbe(I2C0bus, I2C_ADDR_OLED)) {
        _available = false;
        return false;
    }
    static const uint8_t initSeq[] = {
        0xAE,       // Display OFF
        0xD5, 0x80, // Clock div
        0xA8, 0x3F, // Multiplex 64
        0xD3, 0x00, // Display offset 0
        0x40,       // Start line 0
        0x8D, 0x14, // Charge pump ON
        0x20, 0x00, // Horizontal addressing mode
        0xA1,       // Segment remap
        0xC8,       // COM scan dec
        0xDA, 0x12, // COM pins
        0x81, 0xCF, // Contrast
        0xD9, 0xF1, // Precharge
        0xDB, 0x40, // VCOMH
        0xA4,       // Resume RAM
        0xA6,       // Normal display
        0xAF        // Display ON
    };
    for (uint8_t i = 0; i < sizeof(initSeq); i++) {
        if (!sendCmd(initSeq[i])) {
            _available = false;
            return false;
        }
    }
    _available = true;
    drawText(16, 28, "NEO DIMETRIX...");
    flush();
    return true;
#else
    _available = false;
    return false;
#endif
}

void DisplayManager::clear() {
    memset(_buf, 0, sizeof(_buf));
}

void DisplayManager::flush() {
#ifdef ARDUINO
    if (!_available) return;
    sendCmd(0x21); sendCmd(0); sendCmd(127);
    sendCmd(0x22); sendCmd(0); sendCmd(7);

    // Send 8 pixel bytes + 1 control byte (0x40) per I2C transfer
    // to stay well under ARIES Core 1.1.3 16-byte Wire buffer limit.
    uint8_t pkt[1 + NDM_WIRE_CHUNK_BYTES];
    pkt[0] = 0x40;
    for (uint16_t offset = 0; offset < OLED_BUF_SIZE; offset += NDM_WIRE_CHUNK_BYTES) {
        memcpy(&pkt[1], &_buf[offset], NDM_WIRE_CHUNK_BYTES);
        ndmI2cWriteBytes(I2C0bus, I2C_ADDR_OLED, pkt, 1 + NDM_WIRE_CHUNK_BYTES);
    }
#endif
}

void DisplayManager::setPixel(int16_t x, int16_t y, bool on) {
    if (x < 0 || x >= OLED_W || y < 0 || y >= OLED_H) return;
    uint16_t idx = (uint16_t)x + ((uint16_t)(y >> 3) * OLED_W);
    uint8_t mask = (uint8_t)(1U << (y & 7));
    if (on) _buf[idx] |= mask;
    else    _buf[idx] &= (uint8_t)~mask;
}

void DisplayManager::drawHLine(int16_t x, int16_t y, int16_t w, bool dotted) {
    for (int16_t i = 0; i < w; i++) {
        if (!dotted || ((i & 1) == 0)) setPixel(x + i, y, true);
    }
}

void DisplayManager::drawVLine(int16_t x, int16_t y, int16_t h) {
    for (int16_t i = 0; i < h; i++) setPixel(x, y + i, true);
}

void DisplayManager::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, bool fill) {
    if (fill) {
        for (int16_t yy = y; yy < y + h; yy++) drawHLine(x, yy, w, false);
    } else {
        drawHLine(x, y, w);
        drawHLine(x, y + h - 1, w);
        drawVLine(x, y, h);
        drawVLine(x + w - 1, y, h);
    }
}

void DisplayManager::drawChar(int16_t x, int16_t y, char c, bool invert) {
    if (c < 0x20 || c > 0x7A) c = '?';
    const uint8_t* glyph = FONT5X7[c - 0x20];
    for (int8_t col = 0; col < 5; col++) {
        uint8_t bits = glyph[col];
        for (int8_t row = 0; row < 7; row++) {
            bool on = (bits & (1U << row)) != 0;
            if (invert) on = !on;
            setPixel(x + col, y + row, on);
        }
    }
    if (invert) {
        for (int8_t row = 0; row < 7; row++) setPixel(x + 5, y + row, true);
    }
}

void DisplayManager::drawText(int16_t x, int16_t y, const char* s, bool invert) {
    if (!s) return;
    while (*s && x <= OLED_W - 6) {
        drawChar(x, y, *s, invert);
        x += 6;
        s++;
    }
}

void DisplayManager::drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct) {
    if (pct > 100) pct = 100;
    drawRect(x, y, w, h, false);
    int16_t fillW = (int16_t)(((int32_t)(w - 2) * pct) / 100L);
    if (fillW > 0) drawRect(x + 1, y + 1, fillW, h - 2, true);
}

void DisplayManager::showWelcome(const NdmSystemStatus& st) {
    clear();
    drawRect(0, 0, 128, 11, true);
    drawText(16, 2, "NEO DIMETRIX", true);
    drawText(4, 14, "Pediatric Growth Aid");
    drawHLine(0, 23, 128);

    char line[24];
    NdmBufWriter w1; w1.init(line, sizeof(line)); w1.putStr("WiFi:"); w1.putStr(st.wifiConnected ? "OK " : "OFF"); w1.putStr(" SD:"); w1.putStr(st.sdOk ? "OK" : "ERR");
    drawText(2, 27, line);

    NdmBufWriter w2; w2.init(line, sizeof(line)); w2.putStr("RTC :"); w2.putStr(st.rtcOk ? "OK " : "ERR"); w2.putStr(" Queue:"); w2.putUInt(st.pendingUploads);
    drawText(2, 37, line);

    drawHLine(0, 48, 128);
    drawText(4, 53, st.sdOk ? "Press # to Start" : "Insert SD Card!");
    flush();
}

void DisplayManager::showBcnInput(const char* bcn, uint8_t modeIdx) {
    clear();
    drawText(0, 0, "ENTER BIRTH CERT ID");
    drawHLine(0, 9, 128);
    drawRect(0, 14, 128, 15, false);
    drawText(4, 18, (bcn && bcn[0]) ? bcn : "_");
    drawText(0, 34, "A:Alpha  B:Num  *:Del");
    drawText(0, 44, "C:Clear  D:/ or -");
    drawText(0, 55, modeIdx == 0 ? "#:Next  Mode:123" : "#:Next  Mode:ABC");
    flush();
}

void DisplayManager::showPatientOptions(const char* bcn, uint8_t selectedOpt) {
    clear();
    char hdr[22];
    NdmBufWriter w; w.init(hdr, sizeof(hdr)); w.putStr("ID:"); w.putStr(bcn, 17);
    drawText(0, 0, hdr);
    drawHLine(0, 9, 128);
    drawText(0, 14, "1. Fetch from Cloud", selectedOpt == 0);
    drawText(0, 25, "2. Fetch from SD",    selectedOpt == 1);
    drawText(0, 36, "3. Load to SD",       selectedOpt == 2);
    drawText(0, 54, "A/B:Move #:OK *:Back");
    flush();
}

void DisplayManager::showNewPatientForm(const char* bcn, const char* name, uint8_t sex,
                                        const char* dobStr, uint8_t activeField) {
    clear();
    drawText(0, 0, "NEW PATIENT DETECTED");
    drawHLine(0, 9, 128);
    char line[22];
    NdmBufWriter w0; w0.init(line, sizeof(line)); w0.putStr("ID:"); w0.putStr(bcn, 16);
    drawText(0, 12, line);

    NdmBufWriter w1; w1.init(line, sizeof(line)); w1.putStr("Name:"); w1.putStr((name && name[0]) ? name : "/", 14);
    drawText(0, 22, line, activeField == 0);

    const char* sexStr = (sex == NDM_SEX_MALE) ? "Male" : (sex == NDM_SEX_FEMALE ? "Female" : "?");
    NdmBufWriter w2; w2.init(line, sizeof(line)); w2.putStr("Sex :"); w2.putStr(sexStr);
    drawText(0, 32, line, activeField == 1);

    NdmBufWriter w3; w3.init(line, sizeof(line)); w3.putStr("DOB :"); w3.putStr((dobStr && dobStr[0]) ? dobStr : "YYYYMMDD", 10);
    drawText(0, 42, line, activeField == 2);

    drawText(0, 55, "#:Next/Save  *:Back");
    flush();
}

void DisplayManager::showPatientLoaded(const NdmPatient& p, uint8_t histCount, bool fromCloud) {
    clear();
    drawText(0, 0, fromCloud ? "CLOUD RECORD READY" : "SD RECORD READY");
    drawHLine(0, 9, 128);
    char line[22];
    NdmBufWriter w0; w0.init(line, sizeof(line)); w0.putStr("ID: "); w0.putStr(p.bcn, 16);
    drawText(0, 13, line);
    NdmBufWriter w1; w1.init(line, sizeof(line)); w1.putStr("Name: "); w1.putStr(p.name, 14);
    drawText(0, 23, line);
    NdmBufWriter w2; w2.init(line, sizeof(line)); w2.putStr("Sex:"); w2.putStr(p.sex == NDM_SEX_MALE ? "M" : "F"); w2.putStr(" Visits:"); w2.putUInt(histCount);
    drawText(0, 33, line);
    drawText(0, 54, "#:Measure  *:Cancel");
    flush();
}

void DisplayManager::showWeightCalStep(uint8_t step, float liveGrams) {
    clear();
    drawText(0, 0, "LET'S MEASURE WEIGHT");
    drawHLine(0, 9, 128);
    if (step == 0) {
        drawText(0, 14, "1. Empty tray (0 g)");
        drawText(0, 25, "Press # to Tare 0g");
    } else if (step == 1) {
        drawText(0, 14, "2. Place 500g weight");
        drawText(0, 25, "Press # to Cal 500g");
    } else if (step == 2) {
        drawText(0, 14, "3. Place 1 kg weight");
        drawText(0, 25, "Press # to Cal 1kg");
    } else {
        drawText(0, 14, "Calibration Complete");
        drawText(0, 25, "Place infant & press #");
    }
    char live[22];
    char kgBuf[10];
    fmtFixed2((int32_t)(liveGrams / 10.0f), kgBuf, sizeof(kgBuf), false);
    NdmBufWriter w; w.init(live, sizeof(live)); w.putStr("Live: "); w.putStr(kgBuf); w.putStr(" kg");
    drawText(0, 40, live);
    drawText(0, 54, "#:Confirm  A:SkipCal");
    flush();
}

void DisplayManager::showMeasureProgress(const char* title, const char* sub, uint8_t pct,
                                         const char* liveVal, uint16_t validCnt) {
    clear();
    drawText(0, 0, title);
    drawHLine(0, 9, 128);
    drawText(0, 13, sub);
    drawProgressBar(0, 25, 128, 10, pct);
    drawText(0, 39, liveVal);
    char line[22];
    NdmBufWriter w; w.init(line, sizeof(line)); w.putStr("Samples:"); w.putUInt(validCnt); w.putStr("  "); w.putUInt(pct); w.putChar('%');
    drawText(0, 53, line);
    flush();
}

void DisplayManager::showZScoreSummary(const NdmAssessmentRecord& rec) {
    clear();
    drawText(0, 0, "WHO Z-SCORE SUMMARY");
    drawHLine(0, 9, 128);

    char wStr[10], lStr[10], z1[10], z2[10], z3[10], line[22];
    fmtFixed2((int32_t)rec.weight_g / 10, wStr, sizeof(wStr), false);
    fmtFixed2((int32_t)rec.length_mm * 10, lStr, sizeof(lStr), false);
    NdmBufWriter w0; w0.init(line, sizeof(line)); w0.putStr("W:"); w0.putStr(wStr); w0.putStr("kg H:"); w0.putStr(lStr); w0.putStr("cm");
    drawText(0, 12, line);

    if (rec.z.whz_x100 != -32768) fmtFixed2(rec.z.whz_x100, z1, sizeof(z1), true);
    else strcpy(z1, "N/A");
    if (rec.z.waz_x100 != -32768) fmtFixed2(rec.z.waz_x100, z2, sizeof(z2), true);
    else strcpy(z2, "N/A");
    if (rec.z.haz_x100 != -32768) fmtFixed2(rec.z.haz_x100, z3, sizeof(z3), true);
    else strcpy(z3, "N/A");

    NdmBufWriter w1; w1.init(line, sizeof(line)); w1.putStr("WHZ:"); w1.putStr(z1); w1.putStr(" WAZ:"); w1.putStr(z2);
    drawText(0, 23, line);
    NdmBufWriter w2; w2.init(line, sizeof(line)); w2.putStr("HAZ:"); w2.putStr(z3);
    drawText(0, 33, line);

    drawText(0, 44, rec.trend.headline);
    drawText(0, 55, "#:NEXT (Chart)");
    flush();
}

void DisplayManager::showGrowthChart(const NdmHistoryPoint* ptsNewestFirst, uint8_t count,
                                     int16_t curZ_x100, const NdmTrendReport& trend) {
    clear();
    // Top title
    drawText(0, 0, "WHZ TREND");
    char zBuf[10];
    if (curZ_x100 != -32768) {
        fmtFixed2(curZ_x100, zBuf, sizeof(zBuf), true);
        drawText(72, 0, zBuf);
    }

    // Plot box: x=[16..125], y=[10..53] representing z in [-3.5 .. +3.5]
    const int16_t x0 = 16, x1 = 125;
    const int16_t yTop = 10, yBot = 53;
    auto zToY = [&](int16_t zx100) -> int16_t {
        if (zx100 > 350) zx100 = 350;
        if (zx100 < -350) zx100 = -350;
        int32_t num = (int32_t)(350 - zx100) * (yBot - yTop);
        return (int16_t)(yTop + (num / 700));
    };

    drawVLine(x0, yTop, yBot - yTop + 1);
    drawText(0, zToY(200) - 3, "+2");
    drawText(4, zToY(0) - 3, "0");
    drawText(0, zToY(-200) - 3, "-2");
    drawText(0, zToY(-300) - 3, "-3");

    drawHLine(x0, zToY(200),  x1 - x0, true);
    drawHLine(x0, zToY(0),    x1 - x0, true);
    drawHLine(x0, zToY(-200), x1 - x0, true);
    drawHLine(x0, zToY(-300), x1 - x0, true);

    // Build chronological array (oldest -> newest, plus current)
    int16_t vals[NDM_MAX_HISTORY + 1];
    uint8_t n = 0;
    for (int8_t i = (int8_t)count - 1; i >= 0; i--) {
        if (ptsNewestFirst[i].z_x100 != -32768) {
            vals[n++] = ptsNewestFirst[i].z_x100;
        }
    }
    if (curZ_x100 != -32768 && n < NDM_MAX_HISTORY + 1) {
        vals[n++] = curZ_x100;
    }

    if (n > 0) {
        int16_t prevX = 0, prevY = 0;
        for (uint8_t i = 0; i < n; i++) {
            int16_t px = (n == 1) ? ((x0 + x1) / 2)
                                  : (int16_t)(x0 + 4 + ((int32_t)i * (x1 - x0 - 8)) / (n - 1));
            int16_t py = zToY(vals[i]);
            drawRect(px - 1, py - 1, 3, 3, true);
            if (i > 0) {
                // Bresenham line
                int16_t dx = abs(px - prevX), sx = prevX < px ? 1 : -1;
                int16_t dy = -abs(py - prevY), sy = prevY < py ? 1 : -1;
                int16_t err = dx + dy, cx = prevX, cy = prevY;
                while (true) {
                    setPixel(cx, cy, true);
                    if (cx == px && cy == py) break;
                    int16_t e2 = 2 * err;
                    if (e2 >= dy) { err += dy; cx += sx; }
                    if (e2 <= dx) { err += dx; cy += sy; }
                }
            }
            prevX = px; prevY = py;
        }
    }

    drawText(0, 56, trend.headline);
    flush();
}

void DisplayManager::showTrendAlert(const NdmTrendReport& trend) {
    clear();
    drawRect(0, 0, 128, 11, trend.alertLevel != NDM_ALERT_OK);
    drawText(2, 2, trend.alertLevel == NDM_ALERT_DANGER ? "SIGNIFICANT DEVIATION" :
                   (trend.alertLevel == NDM_ALERT_WATCH ? "EARLY ATTENTION" : "GROWTH STATUS OK"),
             trend.alertLevel != NDM_ALERT_OK);
    drawText(0, 15, trend.headline);
    // Word-wrap detail across 3 lines (21 chars each)
    char buf[22];
    size_t len = strlen(trend.detail);
    for (uint8_t row = 0; row < 3; row++) {
        size_t off = row * 21;
        if (off >= len) break;
        strncpy(buf, trend.detail + off, 21);
        buf[21] = '\0';
        drawText(0, 26 + row * 9, buf);
    }
    drawText(0, 55, "#:Save & Finish");
    flush();
}

void DisplayManager::showSyncStatus(const char* title, uint16_t pending, const char* msg) {
    clear();
    drawText(0, 0, title);
    drawHLine(0, 9, 128);
    char line[22];
    NdmBufWriter w; w.init(line, sizeof(line)); w.putStr("Pending Queue: "); w.putUInt(pending);
    drawText(0, 18, line);
    drawText(0, 32, msg ? msg : "");
    drawText(0, 54, "#:OK");
    flush();
}

void DisplayManager::showMessage(const char* line1, const char* line2, const char* line3, const char* footer) {
    clear();
    drawText(0, 4,  line1 ? line1 : "");
    drawText(0, 18, line2 ? line2 : "");
    drawText(0, 32, line3 ? line3 : "");
    drawHLine(0, 49, 128);
    drawText(0, 54, footer ? footer : "#:OK");
    flush();
}
