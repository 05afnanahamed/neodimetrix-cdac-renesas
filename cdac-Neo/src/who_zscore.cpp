#include "who_zscore.h"
#include "../include/config.h"
#include <math.h>
#include <stdlib.h>
#include "ndm_fmt.h"
#ifndef ARDUINO
#include <stdio.h>
#endif
#include <string.h>

#ifdef ARDUINO
#include <SD.h>
#endif

// Verified WHO WFL LUT (450..1100 mm, 5 mm steps, 131 rows) from ndm_wlz.h
static const uint32_t WFL_M_BOYS[131] = {
  24410, 25244, 26077, 26913, 27755, 28609, 29480, 30377, 31308, 32276,
  33278, 34311, 35376, 36477, 37620, 38814, 40060, 41354, 42693, 44066,
  45467, 46892, 48338, 49796, 51259, 52721, 54180, 55632, 57074, 58501,
  59907, 61284, 62632, 63954, 65251, 66527, 67786, 69028, 70255, 71467,
  72666, 73854, 75034, 76206, 77370, 78526, 79674, 80816, 81955, 83092,
  84227, 85358, 86480, 87594, 88697, 89788, 90865, 91927, 92974, 94010,
  95032, 96041, 97033, 98007, 98963, 99902, 100827, 101741, 102649, 103558,
  104475, 105405, 106352, 107322, 108321, 109350, 110415, 111516, 112651, 113817,
  115007, 116218, 117444, 118678, 119916, 121152, 122382, 123603, 124815, 126017,
  127209, 128392, 129569, 130742, 131910, 133075, 134239, 135404, 136572, 137746,
  138928, 140120, 141325, 142544, 143782, 145038, 146316, 147614, 148934, 150275,
  151637, 153018, 154419, 155838, 157276, 158732, 160206, 161697, 163204, 164728,
  166268, 167826, 169401, 170995, 172607, 174237, 175885, 177553, 179242, 180954,
  182689
};
static const uint16_t WFL_S_BOYS[131] = {
  9182, 9153, 9124, 9094, 9065, 9036, 9007, 8977, 8948, 8919,
  8890, 8861, 8831, 8801, 8771, 8741, 8711, 8681, 8651, 8621,
  8592, 8563, 8535, 8507, 8481, 8455, 8430, 8406, 8383, 8362,
  8342, 8324, 8308, 8292, 8279, 8266, 8255, 8245, 8236, 8229,
  8223, 8218, 8215, 8213, 8212, 8212, 8214, 8216, 8219, 8224,
  8229, 8235, 8241, 8248, 8254, 8262, 8269, 8276, 8283, 8289,
  8295, 8301, 8307, 8311, 8314, 8317, 8318, 8318, 8316, 8313,
  8308, 8301, 8293, 8284, 8273, 8260, 8246, 8231, 8215, 8198,
  8181, 8163, 8145, 8128, 8111, 8096, 8082, 8069, 8058, 8048,
  8041, 8034, 8030, 8026, 8025, 8025, 8026, 8029, 8034, 8040,
  8047, 8056, 8067, 8078, 8092, 8106, 8122, 8139, 8157, 8177,
  8198, 8220, 8243, 8267, 8292, 8317, 8343, 8370, 8397, 8425,
  8453, 8481, 8510, 8539, 8568, 8599, 8629, 8660, 8691, 8723,
  8755
};
static const uint32_t WFL_M_GIRLS[131] = {
  24607, 25457, 26306, 27155, 28007, 28867, 29741, 30636, 31560, 32520,
  33518, 34557, 35636, 36754, 37911, 39105, 40332, 41591, 42875, 44179,
  45498, 46827, 48162, 49500, 50837, 52173, 53507, 54834, 56151, 57454,
  58742, 60014, 61270, 62511, 63738, 64948, 66144, 67328, 68501, 69662,
  70812, 71950, 73076, 74189, 75288, 76375, 77448, 78509, 79559, 80599,
  81630, 82651, 83666, 84676, 85679, 86674, 87661, 88638, 89601, 90552,
  91490, 92418, 93337, 94252, 95166, 96086, 97015, 97957, 98915, 99892,
  100891, 101916, 102965, 104041, 105140, 106263, 107410, 108578, 109767, 110974,
  112198, 113435, 114684, 115940, 117201, 118461, 119720, 120976, 122229, 123477,
  124723, 125965, 127205, 128443, 129681, 130920, 132158, 133399, 134643, 135892,
  137146, 138408, 139676, 140953, 142239, 143537, 144848, 146174, 147519, 148882,
  150267, 151676, 153108, 154564, 156046, 157553, 159087, 160645, 162229, 163837,
  165470, 167129, 168814, 170527, 172269, 174039, 175839, 177668, 179526, 181412,
  183324
};
static const uint16_t WFL_S_GIRLS[131] = {
  9029, 9033, 9037, 9040, 9044, 9048, 9052, 9056, 9060, 9064,
  9068, 9072, 9076, 9080, 9085, 9089, 9093, 9098, 9102, 9106,
  9110, 9114, 9118, 9121, 9125, 9128, 9130, 9132, 9134, 9135,
  9136, 9137, 9137, 9136, 9135, 9133, 9131, 9129, 9126, 9123,
  9119, 9115, 9110, 9106, 9101, 9096, 9090, 9085, 9079, 9074,
  9068, 9062, 9056, 9050, 9043, 9037, 9031, 9025, 9018, 9012,
  9005, 8999, 8992, 8985, 8979, 8972, 8965, 8959, 8952, 8946,
  8940, 8934, 8928, 8923, 8918, 8914, 8910, 8906, 8903, 8900,
  8898, 8897, 8895, 8895, 8895, 8895, 8896, 8898, 8900, 8903,
  8906, 8909, 8913, 8918, 8923, 8928, 8934, 8941, 8948, 8955,
  8963, 8972, 8981, 8990, 9000, 9010, 9021, 9033, 9044, 9057,
  9069, 9083, 9096, 9110, 9125, 9139, 9155, 9170, 9186, 9203,
  9219, 9236, 9254, 9271, 9289, 9307, 9326, 9344, 9363, 9382,
  9401
};

float WhoZScoreEngine::computeLmsWithTail(float value, float L, float M, float S) {
    if (value <= 0.0f || M <= 0.0f || S <= 0.0f) return -99.0f;
    float z = 0.0f;
    if (fabsf(L) < 1e-6f) {
        z = logf(value / M) / S;
    } else {
        z = (powf(value / M, L) - 1.0f) / (L * S);
    }

    if (z > 3.0f) {
        float sd3 = (fabsf(L) < 1e-6f) ? (M * expf(3.0f * S)) : (M * powf(1.0f + 3.0f * L * S, 1.0f / L));
        float sd2 = (fabsf(L) < 1e-6f) ? (M * expf(2.0f * S)) : (M * powf(1.0f + 2.0f * L * S, 1.0f / L));
        float sd23 = sd3 - sd2;
        if (sd23 > 1e-6f) z = 3.0f + ((value - sd3) / sd23);
    } else if (z < -3.0f) {
        float sd3 = (fabsf(L) < 1e-6f) ? (M * expf(-3.0f * S)) : (M * powf(1.0f - 3.0f * L * S, 1.0f / L));
        float sd2 = (fabsf(L) < 1e-6f) ? (M * expf(-2.0f * S)) : (M * powf(1.0f - 2.0f * L * S, 1.0f / L));
        float sd23 = sd2 - sd3;
        if (sd23 > 1e-6f) z = -3.0f + ((value - sd3) / sd23);
    }
    return z;
}

static int16_t roundZ(float z) {
    if (z <= -90.0f || isnan(z) || isinf(z)) return -32768;
    float scaled = z * 100.0f;
    return (int16_t)(scaled >= 0.0f ? (scaled + 0.5f) : (scaled - 0.5f));
}

int16_t WhoZScoreEngine::computeWfl_x100(uint8_t sex, uint16_t weight_g, uint16_t length_mm) {
    if (sex != NDM_SEX_MALE && sex != NDM_SEX_FEMALE) return -32768;
    if (length_mm < 450 || length_mm > 1100) return -32768;
    if (weight_g < 300 || weight_g > 30000) return -32768;

    const uint32_t* mTab = (sex == NDM_SEX_MALE) ? WFL_M_BOYS : WFL_M_GIRLS;
    const uint16_t* sTab = (sex == NDM_SEX_MALE) ? WFL_S_BOYS : WFL_S_GIRLS;
    const float L = (sex == NDM_SEX_MALE) ? -0.3521f : -0.3833f;

    uint16_t offset = length_mm - 450;
    uint16_t idx = offset / 5;
    uint16_t rem = offset % 5;

    float M = (float)mTab[idx] * 0.0001f;
    float S = (float)sTab[idx] * 0.00001f;
    if (rem != 0 && idx < 130) {
        float frac = (float)rem / 5.0f;
        float M2 = (float)mTab[idx + 1] * 0.0001f;
        float S2 = (float)sTab[idx + 1] * 0.00001f;
        M += frac * (M2 - M);
        S += frac * (S2 - S);
    }
    float z = computeLmsWithTail((float)weight_g * 0.001f, L, M, S);
    return roundZ(z);
}

bool WhoZScoreEngine::lookupCsvLms(const char* filePath, float targetX, float& outL, float& outM, float& outS) {
    if (!filePath) return false;
#ifdef ARDUINO
    File f = SD.open(filePath, FILE_READ);
    if (!f) return false;
    auto readLine = [&](char* buf, size_t cap) -> bool {
        if (!f.available()) return false;
        size_t n = 0;
        while (f.available() && n + 1 < cap) {
            int c = f.read();
            if (c < 0 || c == '\n') break;
            buf[n++] = (char)c;
        }
        buf[n] = '\0';
        return n > 0;
    };
#else
    FILE* f = fopen(filePath, "r");
    if (!f) return false;
    auto readLine = [&](char* buf, size_t cap) -> bool {
        return fgets(buf, (int)cap, f) != nullptr;
    };
#endif

    char line[96];
    bool hasPrev = false;
    float px = 0, pL = 0, pM = 0, pS = 0;
    bool found = false;

    while (readLine(line, sizeof(line))) {
        if (line[0] < '0' || line[0] > '9') continue;
        char* p = line;
        float x = ndmParseFloat(p, &p); if (*p != ',') continue; p++;
        float L = ndmParseFloat(p, &p); if (*p != ',') continue; p++;
        float M = ndmParseFloat(p, &p); if (*p != ',') continue; p++;
        float S = ndmParseFloat(p, &p);

        if (fabsf(x - targetX) < 1e-4f) {
            outL = L; outM = M; outS = S;
            found = true;
            break;
        }
        if (hasPrev && targetX > px && targetX < x) {
            float frac = (targetX - px) / (x - px);
            outL = pL + frac * (L - pL);
            outM = pM + frac * (M - pM);
            outS = pS + frac * (S - pS);
            found = true;
            break;
        }
        px = x; pL = L; pM = M; pS = S;
        hasPrev = true;
    }

#ifdef ARDUINO
    f.close();
#else
    fclose(f);
#endif
    return found;
}

bool WhoZScoreEngine::initFromSd() {
#ifdef ARDUINO
    return SD.exists("/NEO_DIMETRIX/WHO_REFERENCE/wfa_boys.csv");
#else
    return false;
#endif
}

uint8_t WhoZScoreEngine::classifyZ(int16_t z_x100) {
    if (z_x100 == -32768) return NDM_CLASS_INVALID;
    if (z_x100 < -300) return NDM_CLASS_SAM;
    if (z_x100 < -200) return NDM_CLASS_MAM;
    if (z_x100 <= 200) return NDM_CLASS_NORMAL;
    if (z_x100 <= 300) return NDM_CLASS_OVERWEIGHT;
    return NDM_CLASS_OBESE;
}

const char* WhoZScoreEngine::className(uint8_t cls) {
    switch (cls) {
        case NDM_CLASS_SAM:        return "SAM";
        case NDM_CLASS_MAM:        return "MAM";
        case NDM_CLASS_NORMAL:     return "NORMAL";
        case NDM_CLASS_OVERWEIGHT: return "OVERWT";
        case NDM_CLASS_OBESE:      return "OBESE";
        default:                   return "N/A";
    }
}

void WhoZScoreEngine::evaluate(uint8_t sex, const NdmAge& age, uint16_t weight_g, uint16_t length_mm, NdmZScores& out) {
    out.whz_x100 = computeWfl_x100(sex, weight_g, length_mm);
    out.waz_x100 = -32768;
    out.haz_x100 = -32768;
    out.baz_x100 = -32768;

    float wKg = (float)weight_g * 0.001f;
    float hM  = (float)length_mm * 0.001f;
    float hCm = (float)length_mm * 0.1f;
    out.bmi_x100 = (hM > 0.1f) ? (uint16_t)((wKg / (hM * hM)) * 100.0f + 0.5f) : 0;

    if ((sex == NDM_SEX_MALE || sex == NDM_SEX_FEMALE) && age.valid && age.totalDays <= 1856) {
        const char* wfaPath  = (sex == NDM_SEX_MALE) ? "/NDM/WHO/wfa_b.csv"
                                                     : "/NDM/WHO/wfa_g.csv";
        const char* lhfaPath = (sex == NDM_SEX_MALE) ? "/NDM/WHO/lhfa_b.csv"
                                                     : "/NDM/WHO/lhfa_g.csv";
        const char* bfaPath  = (sex == NDM_SEX_MALE) ? "/NDM/WHO/bfa_b.csv"
                                                     : "/NDM/WHO/bfa_g.csv";
        float L, M, S;
        if (lookupCsvLms(wfaPath, (float)age.totalDays, L, M, S)) {
            out.waz_x100 = roundZ(computeLmsWithTail(wKg, L, M, S));
        }
        if (lookupCsvLms(lhfaPath, (float)age.totalDays, L, M, S)) {
            out.haz_x100 = roundZ(computeLmsWithTail(hCm, L, M, S));
        }
        if (out.bmi_x100 > 0 && lookupCsvLms(bfaPath, (float)age.totalDays, L, M, S)) {
            out.baz_x100 = roundZ(computeLmsWithTail((float)out.bmi_x100 * 0.01f, L, M, S));
        }
    }

    out.whzClass = classifyZ(out.whz_x100);
    out.wazClass = classifyZ(out.waz_x100);
    out.hazClass = classifyZ(out.haz_x100);
}


