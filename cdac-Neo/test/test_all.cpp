#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <math.h>

#include "../include/ndm_types.h"
#include "../src/rtc_manager.h"
#include "../src/ewma_filter.h"
#include "../src/who_zscore.h"
#include "../src/growth_trend.h"
#include "../src/patient_manager.h"
#include "../src/sd_card.h"
#include "../src/load_cell.h"

extern "C" {
#include "../src/nd_proto.h"
}

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
} while(0)

int main() {
    printf("=== NEO DIMETRIX ARIES v3.0 PC Logic & Integration Test Suite ===\n");

    // 1. RTC Exact Age & Leap Year Tests
    NdmAge age{};
    CHECK(RtcManager::isLeapYear(2024) == true, "2024 is leap year");
    CHECK(RtcManager::isLeapYear(2026) == false, "2026 is not leap year");
    CHECK(RtcManager::isValidDate(2024, 2, 29) == true, "2024-02-29 valid");
    CHECK(RtcManager::isValidDate(2025, 2, 29) == false, "2025-02-29 invalid");
    CHECK(RtcManager::calculateExactAge(2024, 2, 29, 2026, 3, 1, age), "Leap-day DOB age");
    CHECK(age.years == 2 && age.months == 0 && age.days == 0, "Exact 2y 0m 0d (leap-day to Mar 1)");
    CHECK(!RtcManager::calculateExactAge(2027, 1, 1, 2026, 12, 19, age), "Future DOB rejected");

    // 2. EWMA Filter & 1-Minute Window Tests
    EwmaWindowFilter ewma;
    ewma.init(0.20f, 1500.0f, 8000.0f, 600.0f, 60000UL);
    ewma.start(0);
    for (uint32_t t = 0; t <= 60000UL; t += 100UL) {
        if (t == 5000UL) {
            CHECK(!ewma.addSample(9999.0f, t), "Overload spike rejected");
        } else if (t == 10000UL) {
            CHECK(!ewma.addSample(7500.0f, t), "Sudden step jump rejected");
        } else {
            CHECK(ewma.addSample(5200.0f, t), "Valid 5200g sample accepted");
        }
    }
    CHECK(ewma.isComplete(60000UL), "60s window complete");
    CHECK(fabsf(ewma.getFinalAverage() - 5200.0f) < 1.0f, "EWMA converges to 5200g");

    // 3. Load Cell Piecewise Calibration Validation
    LoadCellDriver lc;
    lc.setZeroOffset(-486588);
    LoadCellCalTable badCal{3, {0, 100000, 90000}, {0.0f, 500.0f, 1000.0f}};
    lc.setCalTable(badCal);
    float gOut = 0.0f;
    CHECK(!lc.countsToGrams(-386588, gOut), "Non-increasing cal table rejected");
    LoadCellCalTable goodCal{3, {0, 100000, 200000}, {0.0f, 500.0f, 1000.0f}};
    lc.setCalTable(goodCal);
    CHECK(lc.countsToGrams(-386588, gOut) && fabsf(gOut - 500.0f) < 0.5f, "500g interpolation accurate");

    // 4. WHO WFL 7,978 Backend Vector Verification
    FILE* vf = fopen("D:/carrer/neodimetrix-cdac-renesas/firmware_kit/wfl_test_vectors.csv", "r");
    CHECK(vf != nullptr, "Open wfl_test_vectors.csv");
    if (vf) {
        char line[128];
        int vecCount = 0;
        int maxDiff = 0;
        while (fgets(line, sizeof(line), vf)) {
            if (line[0] < '0' || line[0] > '9') continue;
            int sex = 0, l_mm = 0, w_g = 0, exp_z = 0;
            if (sscanf(line, "%d,%d,%d,%d", &sex, &l_mm, &w_g, &exp_z) == 4) {
                int16_t got = WhoZScoreEngine::computeWfl_x100((uint8_t)sex, (uint16_t)w_g, (uint16_t)l_mm);
                int diff = abs((int)got - exp_z);
                if (diff > maxDiff) maxDiff = diff;
                vecCount++;
            }
        }
        fclose(vf);
        printf("WHO WFL Vectors tested: %d, max |dz_x100| = %d (%.2f SD)\n", vecCount, maxDiff, maxDiff / 100.0f);
        CHECK(vecCount == 7978, "All 7978 WHO vectors tested");
        CHECK(maxDiff <= 2, "Matches backend within 0.02 SD");
    }

    // 5. WHO WFA / LHFA CSV Lookup Test
    float L = 0, M = 0, S = 0;
    CHECK(WhoZScoreEngine::lookupCsvLms("D:/carrer/NEO_DIMETRIX_ARIES_V3/data/WHO_REFERENCE/wfa_boys.csv", 183.0f, L, M, S),
          "WFA boys 6.0m lookup");
    float waz = WhoZScoreEngine::computeLmsWithTail(M, L, M, S);
    CHECK(fabsf(waz) < 0.01f, "Median weight gives WAZ ~ 0.00");
    CHECK(WhoZScoreEngine::lookupCsvLms("D:/carrer/NEO_DIMETRIX_ARIES_V3/data/WHO_REFERENCE/bfa_boys.csv", 183.0f, L, M, S),
          "BFA boys 183d lookup");
    float baz = WhoZScoreEngine::computeLmsWithTail(M, L, M, S);
    CHECK(fabsf(baz) < 0.01f, "Median BMI gives BAZ ~ 0.00");

    // 6. Early Growth Deviation Detection (Examples A & B from Prompt)
    NdmAssessmentRecord cur{};
    NdmTrendReport trend{};
    // Example A: +0.6 -> +0.8 -> +1.0 -> +1.2 (newest-first in history)
    NdmHistoryPoint exA[3] = {
        {3000000, 7200, 660, 100, 0},
        {2000000, 7000, 650,  80, 0},
        {1000000, 6800, 640,  60, 0}
    };
    cur.t_utc = 4000000; cur.weight_g = 7500; cur.length_mm = 670;
    cur.z.whz_x100 = 120; cur.z.whzClass = NDM_CLASS_NORMAL;
    cur.z.wazClass = NDM_CLASS_NORMAL; cur.z.hazClass = NDM_CLASS_NORMAL;
    GrowthTrendEngine::analyze(cur, exA, 3, trend);
    CHECK(trend.alertLevel == NDM_ALERT_WATCH && trend.direction == NDM_TREND_UPWARD && trend.consistentDrift,
          "Example A upward early drift detected");

    // Example B: -0.5 -> -0.9 -> -1.2 -> -1.6
    NdmHistoryPoint exB[3] = {
        {3000000, 6500, 660, -120, 0},
        {2000000, 6450, 650,  -90, 0},
        {1000000, 6400, 640,  -50, 0}
    };
    cur.t_utc = 4000000; cur.weight_g = 6560; cur.length_mm = 680;
    cur.z.whz_x100 = -160; cur.z.whzClass = NDM_CLASS_NORMAL;
    GrowthTrendEngine::analyze(cur, exB, 3, trend);
    CHECK(trend.alertLevel == NDM_ALERT_WATCH && trend.direction == NDM_TREND_DOWNWARD && trend.consistentDrift,
          "Example B downward early drift detected");

    // False-alert safeguard: small isolated jitter (-0.1 -> -0.25)
    NdmHistoryPoint jitter[1] = {{1000000, 7000, 650, -10, 0}};
    cur.t_utc = 2000000; cur.weight_g = 7050; cur.length_mm = 655;
    cur.z.whz_x100 = -25; cur.z.whzClass = NDM_CLASS_NORMAL;
    GrowthTrendEngine::analyze(cur, jitter, 1, trend);
    CHECK(trend.alertLevel == NDM_ALERT_OK, "Small fluctuation does not false-alert");

    // 7. Patient Validation & CRC32
    char normBcn[NDM_BCN_MAX_LEN];
    CHECK(PatientManager::normalizeAndValidateBcn("tn/2026-001", normBcn, sizeof(normBcn)), "BCN valid & uppercased");
    CHECK(strcmp(normBcn, "TN/2026-001") == 0, "BCN uppercase match");
    NdmPatient pat{"TN/2026-001", "/", NDM_SEX_FEMALE, 2026, 4, 15, true, false};
    CHECK(PatientManager::validatePatient(pat), "Unnamed '/' patient valid");
    CHECK(SdCardManager::crc32((const uint8_t*)"123456789", 9) == 0xCBF43926UL, "IEEE CRC32 standard check");

    // 8. nd_proto Batch & CSV History Parse
    nd_record_t r{};
    r.seq = 1; strcpy(r.bcn, "TN/2026-001"); r.sex = 2; r.w_g = 6200; r.l_mm = 610;
    r.z_x100 = -120; r.t = 1797209522; r.tq = 2; strcpy(r.fw, "1.0.0-aries"); strcpy(r.name, "/"); r.dob = 20260415;
    char jbuf[512];
    size_t jlen = nd_build_batch(jbuf, sizeof(jbuf), "ARIES01", 5000, &r, 1);
    CHECK(jlen > 50 && strstr(jbuf, "\"dev\":\"ARIES01\"") != nullptr && strstr(jbuf, "\"dob\":\"2026-04-15\"") != nullptr, "nd_build_batch JSON with name/dob valid");
    uint32_t pdob = 0; char pname[32] = {0};
    const char* hcsv = "1,1,20260415,Aarav\n1797207722,6150,601,26,0\n";
    CHECK(nd_parse_history_profile(hcsv, strlen(hcsv), &pdob, pname, sizeof(pname)) == 0 && pdob == 20260415 && strcmp(pname, "Aarav") == 0, "nd_parse_history_profile valid");

    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

