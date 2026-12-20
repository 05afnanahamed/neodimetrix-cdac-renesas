#ifndef NDM_RTC_MANAGER_H
#define NDM_RTC_MANAGER_H

#include "../include/ndm_types.h"

class RtcManager {
public:
    bool begin();
    bool isAvailable() const { return _available; }
    bool readUtc(NdmDateTime& out);
    bool setFromUnixUtc(uint32_t unixUtc);

    // Pure calendar helpers (leap-year aware, testable without hardware)
    static bool isLeapYear(uint16_t year);
    static uint8_t daysInMonth(uint16_t year, uint8_t month);
    static bool isValidDate(uint16_t year, uint8_t month, uint8_t day);
    static uint32_t toUnixUtc(uint16_t year, uint8_t month, uint8_t day,
                              uint8_t hour, uint8_t minute, uint8_t second);
    static void fromUnixUtc(uint32_t unixUtc, NdmDateTime& out);
    static bool calculateExactAge(uint16_t dobY, uint8_t dobM, uint8_t dobD,
                                  uint16_t curY, uint8_t curM, uint8_t curD,
                                  NdmAge& outAge);
    static void formatIstDate(uint32_t unixUtc, char* out, uint8_t cap);

private:
    bool _available = false;
    static uint8_t bcd2dec(uint8_t b) { return ((b >> 4) * 10) + (b & 0x0F); }
    static uint8_t dec2bcd(uint8_t d) { return ((d / 10) << 4) | (d % 10); }
};

#endif // NDM_RTC_MANAGER_H
