#include "patient_manager.h"
#include "rtc_manager.h"
#include <string.h>
#include <stdlib.h>

bool PatientManager::normalizeAndValidateBcn(const char* raw, char* out, size_t cap) {
    if (!raw || !out || cap < 21) return false;
    size_t len = strlen(raw);
    if (len < 6 || len > 20) return false;
    for (size_t i = 0; i < len; i++) {
        char c = raw[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '/';
        if (!ok) return false;
        out[i] = c;
    }
    out[len] = '\0';
    return true;
}

bool PatientManager::validateDobString(const char* yyyymmdd, uint16_t& y, uint8_t& m, uint8_t& d) {
    if (!yyyymmdd || strlen(yyyymmdd) != 8) return false;
    for (uint8_t i = 0; i < 8; i++) {
        if (yyyymmdd[i] < '0' || yyyymmdd[i] > '9') return false;
    }
    char yBuf[5] = {yyyymmdd[0], yyyymmdd[1], yyyymmdd[2], yyyymmdd[3], '\0'};
    char mBuf[3] = {yyyymmdd[4], yyyymmdd[5], '\0'};
    char dBuf[3] = {yyyymmdd[6], yyyymmdd[7], '\0'};
    y = (uint16_t)atoi(yBuf);
    m = (uint8_t)atoi(mBuf);
    d = (uint8_t)atoi(dBuf);
    return RtcManager::isValidDate(y, m, d);
}

bool PatientManager::validatePatient(const NdmPatient& p) {
    char tmp[NDM_BCN_MAX_LEN];
    if (!normalizeAndValidateBcn(p.bcn, tmp, sizeof(tmp))) return false;
    if (p.name[0] == '\0') return false; // "/" is valid when unnamed
    if (p.sex != NDM_SEX_MALE && p.sex != NDM_SEX_FEMALE) return false;
    return RtcManager::isValidDate(p.dobYear, p.dobMonth, p.dobDay);
}
