#ifndef NDM_PATIENT_MANAGER_H
#define NDM_PATIENT_MANAGER_H

#include "../include/ndm_types.h"

class PatientManager {
public:
    static bool normalizeAndValidateBcn(const char* raw, char* out, size_t cap);
    static bool validateDobString(const char* yyyymmdd, uint16_t& y, uint8_t& m, uint8_t& d);
    static bool validatePatient(const NdmPatient& p);
};

#endif // NDM_PATIENT_MANAGER_H
