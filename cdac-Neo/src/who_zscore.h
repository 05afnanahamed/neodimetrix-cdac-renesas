#ifndef NDM_WHO_ZSCORE_H
#define NDM_WHO_ZSCORE_H

#include "../include/ndm_types.h"

class WhoZScoreEngine {
public:
    // Load optional WFA/LHFA/BFA tables from SD card (/NEO_DIMETRIX/WHO_REFERENCE/*.csv)
    // WFL/WHZ is always available in SRAM without SD.
    bool initFromSd();

    // Compute all available WHO Z-scores (WHZ/WFL, WAZ, HAZ, BMI, and BAZ if table loaded)
    void evaluate(uint8_t sex, const NdmAge& age, uint16_t weight_g, uint16_t length_mm, NdmZScores& out);

    // Individual LMS evaluation with WHO +-3 SD tail extension
    static float computeLmsWithTail(float value, float L, float M, float S);
    static int16_t computeWfl_x100(uint8_t sex, uint16_t weight_g, uint16_t length_mm);
    static uint8_t classifyZ(int16_t z_x100);
    static const char* className(uint8_t cls);

    // Pure CSV LMS table lookup helper (x,L,M,S rows sorted by x)
    static bool lookupCsvLms(const char* filePath, float targetX, float& outL, float& outM, float& outS);
};

#endif // NDM_WHO_ZSCORE_H
