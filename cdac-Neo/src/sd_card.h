#ifndef NDM_SD_CARD_H
#define NDM_SD_CARD_H

#include "../include/ndm_types.h"
#include "load_cell.h"

class SdCardManager {
public:
    bool begin();
    bool isAvailable() const { return _available; }

    // Config & calibration
    bool loadConfig(NdmConfig& cfg);
    bool saveCalibration(int32_t zeroOffset, const LoadCellCalTable& cal);
    bool loadCalibration(int32_t& zeroOffset, LoadCellCalTable& cal);

    // Persistent sequence number (never reused)
    uint32_t allocateNextSeq(uint16_t& outEp);

    // Patient profile & longitudinal history
    bool patientExists(const char* bcn);
    bool savePatientProfile(const NdmPatient& p);
    bool loadPatientProfile(const char* bcn, NdmPatient& p);
    bool appendAssessment(const NdmAssessmentRecord& rec);
    uint8_t loadPatientHistory(const char* bcn, NdmHistoryPoint* outNewestFirst, uint8_t maxPts);
    bool cacheCloudHistory(const char* bcn, uint8_t sex, uint32_t dob_yyyymmdd, const char* name, const NdmHistoryPoint* pts, uint8_t count);

    // Offline-first upload queue (append-only CSV with CRC32 + cursor)
    bool enqueuePending(const NdmAssessmentRecord& rec);
    uint16_t getPendingCount();
    uint8_t peekPendingBatch(NdmAssessmentRecord* outBatch, uint8_t maxItems);
    bool advanceQueueCursor(uint8_t ackedCount, const uint8_t* ackCodes, const uint8_t* reasons);

    // Logging
    void logEvent(const char* tag, const char* msg);

    // Pure CRC32 helper (IEEE 802.3)
    static uint32_t crc32(const uint8_t* data, size_t len);
    static void sanitizeBcnForPath(const char* bcn, char* out, size_t cap);

private:
    bool     _available = false;
    uint32_t _seq = 1;
    uint16_t _ep = 0;

    void ensureDirs();
    bool loadSeqState();
    bool saveSeqState();
};

#endif // NDM_SD_CARD_H
