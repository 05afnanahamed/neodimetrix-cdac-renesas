#include "nd_zscore.h"
#include "wfl_lut.h"

/* round-to-nearest division, ties away from zero (identical to the Python reference) */
static int32_t div_round(int32_t n, int32_t d)
{
    int32_t an = n < 0 ? -n : n, ad = d < 0 ? -d : d;
    int32_t q = (2 * an + ad) / (2 * ad);
    return ((n >= 0) == (d > 0)) ? q : -q;
}

int16_t nd_wfl_z_x100(uint8_t sex, uint16_t length_mm, uint16_t weight_g)
{
    int32_t w[ND_LUT_SD_COUNT];
    uint32_t idx, i, f;
    int k;
    int32_t z, g = (int32_t)weight_g;

    if ((sex != 1 && sex != 2) || length_mm < ND_LUT_LEN_MIN_MM ||
        length_mm > ND_LUT_LEN_MIN_MM + (ND_LUT_ROWS - 1) * ND_LUT_LEN_STEP_MM)
        return ND_Z_NONE;

    idx = (uint32_t)(length_mm - ND_LUT_LEN_MIN_MM);
    i = idx / ND_LUT_LEN_STEP_MM;
    f = idx % ND_LUT_LEN_STEP_MM;
    if (i == ND_LUT_ROWS - 1) { i = ND_LUT_ROWS - 2; f = ND_LUT_LEN_STEP_MM; }

    /* linear interpolation of every SD curve between the two neighbouring 0.5 cm rows */
    for (k = 0; k < ND_LUT_SD_COUNT; k++) {
        int32_t a = ND_WFL_LUT[sex - 1][i][k], b = ND_WFL_LUT[sex - 1][i + 1][k];
        w[k] = f ? a + ((b - a) * (int32_t)f + ND_LUT_LEN_STEP_MM / 2) / ND_LUT_LEN_STEP_MM : a;
    }

    if (g <= w[0]) {                       /* below -3 SD: WHO tail adjustment */
        z = -300 + div_round(100 * (g - w[0]), w[1] - w[0]);
    } else if (g >= w[6]) {                /* above +3 SD */
        z = 300 + div_round(100 * (g - w[6]), w[6] - w[5]);
    } else {
        k = 0;
        while (g >= w[k + 1]) k++;         /* 7 entries: a linear scan beats a binary search here */
        z = (k - 3) * 100 + div_round(100 * (g - w[k]), w[k + 1] - w[k]);
    }
    if (z > 2000) z = 2000;
    if (z < -2000) z = -2000;
    return (int16_t)z;
}
