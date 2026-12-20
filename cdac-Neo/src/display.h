#ifndef NDM_DISPLAY_H
#define NDM_DISPLAY_H

#include "../include/ndm_types.h"

#define OLED_W 128
#define OLED_H 64
#define OLED_BUF_SIZE ((OLED_W * OLED_H) / 8)

class DisplayManager {
public:
    bool begin();
    bool isAvailable() const { return _available; }
    void clear();
    void flush();

    // Drawing primitives
    void setPixel(int16_t x, int16_t y, bool on = true);
    void drawHLine(int16_t x, int16_t y, int16_t w, bool dotted = false);
    void drawVLine(int16_t x, int16_t y, int16_t h);
    void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, bool fill = false);
    void drawChar(int16_t x, int16_t y, char c, bool invert = false);
    void drawText(int16_t x, int16_t y, const char* s, bool invert = false);
    void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct);

    // High-level workflow screens
    void showWelcome(const NdmSystemStatus& st);
    void showBcnInput(const char* bcn, uint8_t modeIdx);
    void showPatientOptions(const char* bcn, uint8_t selectedOpt);
    void showNewPatientForm(const char* bcn, const char* name, uint8_t sex,
                            const char* dobStr, uint8_t activeField);
    void showPatientLoaded(const NdmPatient& p, uint8_t histCount, bool fromCloud);
    void showWeightCalStep(uint8_t step, float liveGrams);
    void showMeasureProgress(const char* title, const char* sub, uint8_t pct,
                             const char* liveVal, uint16_t validCnt);
    void showZScoreSummary(const NdmAssessmentRecord& rec);
    void showGrowthChart(const NdmHistoryPoint* ptsNewestFirst, uint8_t count,
                         int16_t curZ_x100, const NdmTrendReport& trend);
    void showTrendAlert(const NdmTrendReport& trend);
    void showSyncStatus(const char* title, uint16_t pending, const char* msg);
    void showMessage(const char* line1, const char* line2, const char* line3, const char* footer);

private:
    bool    _available = false;
    uint8_t _buf[OLED_BUF_SIZE];
    bool sendCmd(uint8_t cmd);
};

#endif // NDM_DISPLAY_H
