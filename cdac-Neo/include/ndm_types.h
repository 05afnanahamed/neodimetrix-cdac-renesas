#ifndef NDM_TYPES_H
#define NDM_TYPES_H

#include <stdint.h>
#include <stdbool.h>

#define NDM_BCN_MAX_LEN      21
#define NDM_NAME_MAX_LEN     32
#define NDM_MAX_HISTORY      10
#define NDM_HOST_MAX_LEN     64
#define NDM_TOKEN_MAX_LEN    64
#define NDM_SSID_MAX_LEN     33
#define NDM_PASS_MAX_LEN     65

// Sex codes matching backend API (0=unknown, 1=male, 2=female)
enum NdmSex : uint8_t {
    NDM_SEX_UNKNOWN = 0,
    NDM_SEX_MALE    = 1,
    NDM_SEX_FEMALE  = 2
};

enum NdmZClass : uint8_t {
    NDM_CLASS_SAM        = 0, // z < -3.0
    NDM_CLASS_MAM        = 1, // -3.0 <= z < -2.0
    NDM_CLASS_NORMAL     = 2, // -2.0 <= z <= +2.0
    NDM_CLASS_OVERWEIGHT = 3, // +2.0 < z <= +3.0
    NDM_CLASS_OBESE      = 4, // z > +3.0
    NDM_CLASS_INVALID    = 255
};

enum NdmTrendDir : uint8_t {
    NDM_TREND_BASELINE = 0,
    NDM_TREND_STABLE   = 1,
    NDM_TREND_UPWARD   = 2,
    NDM_TREND_DOWNWARD = 3
};

enum NdmAlertLevel : uint8_t {
    NDM_ALERT_OK       = 0, // NORMAL GROWTH TRAJECTORY
    NDM_ALERT_WATCH    = 1, // EARLY ATTENTION RECOMMENDED
    NDM_ALERT_DANGER   = 2  // SIGNIFICANT DEVIATION / FURTHER ASSESSMENT REQUIRED
};

// Device flag bits (aligned with backend DEVICE_INTEGRATION.md)
#define NDM_FLAG_SAM              (1U << 0)
#define NDM_FLAG_MAM              (1U << 1)
#define NDM_FLAG_TREND_DANGER     (1U << 2)
#define NDM_FLAG_LOW_BATTERY      (1U << 3)
#define NDM_FLAG_UNSTABLE_READING (1U << 4)
#define NDM_FLAG_SEX_UNKNOWN      (1U << 5)
#define NDM_FLAG_OUT_OF_RANGE     (1U << 6)
#define NDM_FLAG_TEMP_COMP        (1U << 7)

struct NdmDateTime {
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    uint32_t unixUtc;
    bool     valid;
};

struct NdmAge {
    uint16_t years;
    uint8_t  months;
    uint8_t  days;
    uint16_t totalDays;
    float    exactMonths; // For WHO WAZ / HAZ / BAZ table lookup
    bool     valid;
};

struct NdmPatient {
    char     bcn[NDM_BCN_MAX_LEN];
    char     name[NDM_NAME_MAX_LEN]; // "/" allowed when baby is unnamed
    uint8_t  sex;                    // NdmSex
    uint16_t dobYear;
    uint8_t  dobMonth;
    uint8_t  dobDay;
    bool     registeredLocally;
    bool     syncedToCloud;
};

struct NdmZScores {
    int16_t whz_x100; // Weight-for-length/height z x 100 (-32768 if N/A)
    int16_t waz_x100; // Weight-for-age z x 100 (-32768 if N/A)
    int16_t haz_x100; // Length/height-for-age z x 100 (-32768 if N/A)
    int16_t baz_x100; // BMI-for-age z x 100 (-32768 if BAZ LUT unavailable)
    uint16_t bmi_x100; // BMI * 100 (kg/m^2 * 100)
    uint8_t whzClass;
    uint8_t wazClass;
    uint8_t hazClass;
};

struct NdmHistoryPoint {
    uint32_t t_utc;
    uint16_t weight_g;
    uint16_t length_mm;
    int16_t  z_x100;
    uint16_t flags;
};

struct NdmTrendReport {
    uint8_t  direction;      // NdmTrendDir
    uint8_t  alertLevel;     // NdmAlertLevel
    int16_t  deltaZ_x100;    // Current - Previous WHZ (x100)
    int16_t  projectedZ_x100;// 30-day linear projection (x100), or -32768
    bool     consistentDrift;// >= 3 visits moving monotonically toward limit
    bool     weightLossAlert;// >= 2% weight loss
    bool     stagnationAlert;// < 50g gain over >= 14 days
    char     headline[36];   // Short OLED message
    char     detail[96];     // Healthcare worker guidance
};

struct NdmAssessmentRecord {
    uint32_t seq;
    uint16_t ep;
    char     bcn[NDM_BCN_MAX_LEN];
    uint8_t  sex;
    char     name[NDM_NAME_MAX_LEN];
    uint32_t dob_yyyymmdd;
    uint16_t weight_g;
    uint16_t length_mm;
    uint8_t  mode;           // 0 = recumbent, 1 = standing
    int16_t  temp_x10;       // 32767 = none
    uint16_t bat_mv;
    NdmZScores z;
    uint16_t flags;
    uint32_t t_utc;
    uint8_t  tq;             // 0=none, 1=manual, 2=server
    uint32_t m_ms;           // millis() at measurement
    NdmAge   age;
    NdmTrendReport trend;
    bool     synced;
};

struct NdmConfig {
    char     devCode[16];
    char     wifiSsid[NDM_SSID_MAX_LEN];
    char     wifiPass[NDM_PASS_MAX_LEN];
    char     apiHost[NDM_HOST_MAX_LEN];
    uint16_t apiPort;
    uint8_t  useTls;
    char     apiToken[NDM_TOKEN_MAX_LEN];
};

struct NdmSystemStatus {
    bool     oledOk;
    bool     rtcOk;
    bool     keypadOk;
    bool     sdOk;
    bool     tofOk;
    bool     hx711Ok;
    bool     espOk;
    bool     wifiConnected;
    uint16_t pendingUploads;
    uint16_t batMv;
};

#endif // NDM_TYPES_H
