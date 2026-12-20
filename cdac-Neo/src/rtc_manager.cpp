#include "rtc_manager.h"
#include "../include/config.h"

#ifdef ARDUINO
#include "i2c_bus.h"
#endif

bool RtcManager::isLeapYear(uint16_t year) {
    return ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
}

uint8_t RtcManager::daysInMonth(uint16_t year, uint8_t month) {
    static const uint8_t kDays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && isLeapYear(year)) return 29;
    return kDays[month - 1];
}

bool RtcManager::isValidDate(uint16_t year, uint8_t month, uint8_t day) {
    if (year < 1970 || year > 2099) return false;
    uint8_t dim = daysInMonth(year, month);
    if (dim == 0) return false;
    return (day >= 1 && day <= dim);
}

static uint32_t daysSinceEpoch(uint16_t year, uint8_t month, uint8_t day) {
    uint32_t days = 0;
    for (uint16_t y = 1970; y < year; y++) {
        days += RtcManager::isLeapYear(y) ? 366UL : 365UL;
    }
    for (uint8_t m = 1; m < month; m++) {
        days += RtcManager::daysInMonth(year, m);
    }
    days += (uint32_t)(day - 1);
    return days;
}

uint32_t RtcManager::toUnixUtc(uint16_t year, uint8_t month, uint8_t day,
                               uint8_t hour, uint8_t minute, uint8_t second) {
    if (!isValidDate(year, month, day)) return 0;
    if (hour > 23 || minute > 59 || second > 59) return 0;
    uint32_t d = daysSinceEpoch(year, month, day);
    return d * 86400UL + (uint32_t)hour * 3600UL + (uint32_t)minute * 60UL + (uint32_t)second;
}

void RtcManager::fromUnixUtc(uint32_t unixUtc, NdmDateTime& out) {
    out.unixUtc = unixUtc;
    uint32_t rem = unixUtc % 86400UL;
    uint32_t days = unixUtc / 86400UL;
    out.hour = (uint8_t)(rem / 3600UL);
    rem %= 3600UL;
    out.minute = (uint8_t)(rem / 60UL);
    out.second = (uint8_t)(rem % 60UL);

    uint16_t y = 1970;
    while (true) {
        uint32_t dy = isLeapYear(y) ? 366UL : 365UL;
        if (days < dy) break;
        days -= dy;
        y++;
    }
    out.year = y;

    uint8_t m = 1;
    while (m <= 12) {
        uint8_t dm = daysInMonth(y, m);
        if (days < dm) break;
        days -= dm;
        m++;
    }
    out.month = m;
    out.day = (uint8_t)(days + 1);
    out.valid = true;
}

bool RtcManager::calculateExactAge(uint16_t dobY, uint8_t dobM, uint8_t dobD,
                                 uint16_t curY, uint8_t curM, uint8_t curD,
                                 NdmAge& outAge) {
    outAge.valid = false;
    outAge.years = 0;
    outAge.months = 0;
    outAge.days = 0;
    outAge.totalDays = 0;
    outAge.exactMonths = 0.0f;

    if (!isValidDate(dobY, dobM, dobD) || !isValidDate(curY, curM, curD)) {
        return false;
    }

    uint32_t dobDays = daysSinceEpoch(dobY, dobM, dobD);
    uint32_t curDays = daysSinceEpoch(curY, curM, curD);
    if (curDays < dobDays) {
        return false; // DOB in the future
    }

    int y = (int)curY - (int)dobY;
    int m = (int)curM - (int)dobM;
    int d = (int)curD - (int)dobD;

    if (d < 0) {
        m--;
        uint8_t prevM = (curM == 1) ? 12 : (curM - 1);
        uint16_t prevY = (curM == 1) ? (curY - 1) : curY;
        d += (int)daysInMonth(prevY, prevM);
    }
    if (m < 0) {
        y--;
        m += 12;
    }

    outAge.years = (uint16_t)y;
    outAge.months = (uint8_t)m;
    outAge.days = (uint8_t)d;
    outAge.totalDays = (uint16_t)(curDays - dobDays);
    // WHO Child Growth Standards use 30.4375 days/month
    outAge.exactMonths = (float)outAge.totalDays / 30.4375f;
    outAge.valid = true;
    return true;
}

void RtcManager::formatIstDate(uint32_t unixUtc, char* out, uint8_t cap) {
    if (!out || cap < 11) return;
    if (unixUtc == 0) {
        out[0] = '-'; out[1] = '-'; out[2] = '\0';
        return;
    }
    NdmDateTime dt;
    fromUnixUtc(unixUtc + ((uint32_t)NDM_TZ_OFFSET_MIN * 60UL), dt);
    out[0] = '0' + (dt.year / 1000) % 10;
    out[1] = '0' + (dt.year / 100) % 10;
    out[2] = '0' + (dt.year / 10) % 10;
    out[3] = '0' + dt.year % 10;
    out[4] = '-';
    out[5] = '0' + (dt.month / 10);
    out[6] = '0' + (dt.month % 10);
    out[7] = '-';
    out[8] = '0' + (dt.day / 10);
    out[9] = '0' + (dt.day % 10);
    out[10] = '\0';
}

bool RtcManager::begin() {
#ifdef ARDUINO
    _available = ndmI2cProbe(I2C0bus, I2C_ADDR_RTC);
    return _available;
#else
    _available = false;
    return false;
#endif
}

bool RtcManager::readUtc(NdmDateTime& out) {
    out.valid = false;
#ifdef ARDUINO
    if (!_available) return false;
    uint8_t buf[7];
    if (!ndmI2cReadReg(I2C0bus, I2C_ADDR_RTC, 0x00, buf, 7)) return false;
    out.second = bcd2dec(buf[0] & 0x7F);
    out.minute = bcd2dec(buf[1] & 0x7F);
    out.hour   = bcd2dec(buf[2] & 0x3F);
    out.day    = bcd2dec(buf[4] & 0x3F);
    out.month  = bcd2dec(buf[5] & 0x1F);
    out.year   = 2000 + bcd2dec(buf[6]);
    out.unixUtc = toUnixUtc(out.year, out.month, out.day, out.hour, out.minute, out.second);
    out.valid = (out.unixUtc > 0);
    return out.valid;
#else
    return false;
#endif
}

bool RtcManager::setFromUnixUtc(uint32_t unixUtc) {
#ifdef ARDUINO
    if (!_available || unixUtc == 0) return false;
    NdmDateTime dt;
    fromUnixUtc(unixUtc, dt);
    uint8_t pkt[8];
    pkt[0] = 0x00;
    pkt[1] = dec2bcd(dt.second);
    pkt[2] = dec2bcd(dt.minute);
    pkt[3] = dec2bcd(dt.hour);
    pkt[4] = 1; // day of week
    pkt[5] = dec2bcd(dt.day);
    pkt[6] = dec2bcd(dt.month);
    pkt[7] = dec2bcd((uint8_t)(dt.year - 2000));
    return ndmI2cWriteBytes(I2C0bus, I2C_ADDR_RTC, pkt, 8);
#else
    (void)unixUtc;
    return false;
#endif
}
