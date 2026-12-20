#include "growth_trend.h"
#include "../include/config.h"
#include <string.h>

#include <math.h>

void GrowthTrendEngine::analyze(const NdmAssessmentRecord& cur,
                                const NdmHistoryPoint* histNewestFirst, uint8_t histCount,
                                NdmTrendReport& out) {
    memset(&out, 0, sizeof(out));
    out.direction = NDM_TREND_BASELINE;
    out.alertLevel = NDM_ALERT_OK;
    out.projectedZ_x100 = -32768;

    int16_t curZ = cur.z.whz_x100;
    uint8_t whzCls = cur.z.whzClass;

    // 1. Check immediate Z-score class thresholds (indicator-specific)
    bool isSam = (whzCls == NDM_CLASS_SAM);
    bool isMam = (whzCls == NDM_CLASS_MAM);
    bool isOverwt = (whzCls == NDM_CLASS_OVERWEIGHT);
    bool isObese  = (whzCls == NDM_CLASS_OBESE);
    bool isStunted = (cur.z.hazClass == NDM_CLASS_SAM || cur.z.hazClass == NDM_CLASS_MAM);
    bool isUnderwt = (cur.z.wazClass == NDM_CLASS_SAM || cur.z.wazClass == NDM_CLASS_MAM);

    // 2. Build chronological valid WHZ points (oldest -> newest -> current)
    int16_t zPts[NDM_MAX_HISTORY + 1];
    uint32_t tPts[NDM_MAX_HISTORY + 1];
    uint8_t nPts = 0;
    for (int8_t i = (int8_t)histCount - 1; i >= 0; i--) {
        if (histNewestFirst[i].z_x100 != -32768) {
            zPts[nPts] = histNewestFirst[i].z_x100;
            tPts[nPts] = histNewestFirst[i].t_utc;
            nPts++;
        }
    }
    if (curZ != -32768) {
        zPts[nPts] = curZ;
        tPts[nPts] = cur.t_utc;
        nPts++;
    }

    bool serverDanger = false;
    bool earlyWatch = false;

    if (histCount > 0 && curZ != -32768 && histNewestFirst[0].z_x100 != -32768) {
        out.deltaZ_x100 = (int16_t)(curZ - histNewestFirst[0].z_x100);
        if (out.deltaZ_x100 <= -50)      out.direction = NDM_TREND_DOWNWARD;
        else if (out.deltaZ_x100 >= 50)  out.direction = NDM_TREND_UPWARD;
        else                             out.direction = NDM_TREND_STABLE;

        // Server-aligned Z drop (>= 1.0 SD drop)
        if (out.deltaZ_x100 <= -(int16_t)(NDM_TREND_DANGER_DZ * 100.0f)) {
            serverDanger = true;
        }
        // Early watch Z drop (>= 0.5 SD drop)
        else if (out.deltaZ_x100 <= -(int16_t)(NDM_TREND_WATCH_DZ * 100.0f)) {
            earlyWatch = true;
        }

        // Weight loss >= 2% since last visit
        if (histNewestFirst[0].weight_g > 0) {
            float lossPct = ((float)histNewestFirst[0].weight_g - (float)cur.weight_g) * 100.0f /
                            (float)histNewestFirst[0].weight_g;
            if (lossPct >= NDM_TREND_WLOSS_PCT) {
                out.weightLossAlert = true;
                serverDanger = true;
            }
        }

        // Stagnation: < 50g gain over >= 14 days
        for (uint8_t i = 0; i < histCount; i++) {
            if (cur.t_utc > histNewestFirst[i].t_utc &&
                (cur.t_utc - histNewestFirst[i].t_utc) >= (uint32_t)NDM_TREND_STAG_DAYS * 86400UL) {
                if ((int32_t)cur.weight_g - (int32_t)histNewestFirst[i].weight_g < NDM_TREND_STAG_GAIN_G) {
                    out.stagnationAlert = true;
                    serverDanger = true;
                }
                break;
            }
        }
    }

    // 3. Multi-visit monotonic drift detection (catch gradual drift BEFORE crossing +-2 SD)
    if (nPts >= 3) {
        uint8_t downSteps = 0, upSteps = 0;
        for (uint8_t i = 1; i < nPts; i++) {
            int16_t d = (int16_t)(zPts[i] - zPts[i - 1]);
            if (d <= -10) downSteps++;
            if (d >= 10)  upSteps++;
        }
        int16_t totalSpanZ = (int16_t)(zPts[nPts - 1] - zPts[0]);
        if (downSteps >= 2 && downSteps == (uint8_t)(nPts - 1) && totalSpanZ <= -40) {
            out.consistentDrift = true;
            out.direction = NDM_TREND_DOWNWARD;
            earlyWatch = true;
        } else if (upSteps >= 2 && upSteps == (uint8_t)(nPts - 1) && totalSpanZ >= 40) {
            out.consistentDrift = true;
            out.direction = NDM_TREND_UPWARD;
            earlyWatch = true;
        }

        // Simple 30-day linear projection if timestamps are valid and span >= 7 days
        if (tPts[nPts - 1] > tPts[0] && (tPts[nPts - 1] - tPts[0]) >= 7UL * 86400UL) {
            float sx = 0, sy = 0, sxx = 0, sxy = 0;
            for (uint8_t i = 0; i < nPts; i++) {
                float x = (float)(tPts[i] - tPts[0]) / 86400.0f;
                float y = (float)zPts[i] / 100.0f;
                sx += x; sy += y; sxx += x * x; sxy += x * y;
            }
            float den = (float)nPts * sxx - sx * sx;
            if (fabsf(den) > 1e-6) {
                float b = ((float)nPts * sxy - sx * sy) / den;
                float a = (sy - b * sx) / (float)nPts;
                float xFut = ((float)(tPts[nPts - 1] - tPts[0]) / 86400.0f) + 30.0f;
                float pred = a + b * xFut;
                out.projectedZ_x100 = (int16_t)(pred * 100.0);
                if (b < 0.0 && pred < -2.0 && curZ >= -200) {
                    earlyWatch = true;
                }
            }
        }
    }

    // 4. Final Alert & Healthcare Worker Messaging
    if (isSam || isMam || isObese || serverDanger || isStunted || isUnderwt) {
        out.alertLevel = NDM_ALERT_DANGER;
        if (isSam) {
            strncpy(out.headline, "SAM: SEVERE WASTING", sizeof(out.headline) - 1);
            strncpy(out.detail, "WHZ < -3 SD. Immediate clinical referral required.", sizeof(out.detail) - 1);
        } else if (isMam) {
            strncpy(out.headline, "MAM: MODERATE WASTING", sizeof(out.headline) - 1);
            strncpy(out.detail, "WHZ -3 to -2 SD. Nutrition support & follow-up.", sizeof(out.detail) - 1);
        } else if (isObese) {
            strncpy(out.headline, "ABOVE +3 SD (OBESE)", sizeof(out.headline) - 1);
            strncpy(out.detail, "WHZ > +3 SD. Further dietary assessment advised.", sizeof(out.detail) - 1);
        } else if (isStunted) {
            strncpy(out.headline, "STUNTING (HAZ < -2)", sizeof(out.headline) - 1);
            strncpy(out.detail, "Low height-for-age. Further assessment required.", sizeof(out.detail) - 1);
        } else if (isUnderwt) {
            strncpy(out.headline, "UNDERWEIGHT (WAZ<-2)", sizeof(out.headline) - 1);
            strncpy(out.detail, "Low weight-for-age. Further assessment required.", sizeof(out.detail) - 1);
        } else {
            strncpy(out.headline, "SIGNIFICANT DEVIATION", sizeof(out.headline) - 1);
            strncpy(out.detail, "Sharp drop/loss detected. Further assessment req.", sizeof(out.detail) - 1);
        }
    } else if (earlyWatch || isOverwt) {
        out.alertLevel = NDM_ALERT_WATCH;
        if (out.direction == NDM_TREND_UPWARD || isOverwt) {
            strncpy(out.headline, "MOVING TO UPPER LIMIT", sizeof(out.headline) - 1);
            strncpy(out.detail, "Upward drift toward +2 SD. Early attention advised.", sizeof(out.detail) - 1);
        } else {
            strncpy(out.headline, "MOVING TO LOWER LIMIT", sizeof(out.headline) - 1);
            strncpy(out.detail, "Downward drift toward -2 SD. Early attention adv.", sizeof(out.detail) - 1);
        }
    } else {
        out.alertLevel = NDM_ALERT_OK;
        strncpy(out.headline, "NORMAL GROWTH TRAJ.", sizeof(out.headline) - 1);
        strncpy(out.detail, "Within reference limits. Continue routine care.", sizeof(out.detail) - 1);
    }
}

