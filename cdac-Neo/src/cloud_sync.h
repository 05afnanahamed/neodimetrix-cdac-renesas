#ifndef NDM_CLOUD_SYNC_H
#define NDM_CLOUD_SYNC_H

#include "../include/ndm_types.h"
#include "wifi_manager.h"
#include "sd_card.h"
#include "rtc_manager.h"

class CloudSyncManager {
public:
    void begin(WifiManager* wifi, SdCardManager* sd, RtcManager* rtc, const NdmConfig* cfg);

    // Sync DS3231 RTC from GET /api/v1/time
    bool syncServerTime();

    // Fetch patient history & profile from POST /api/v1/device/history?fmt=csv
    bool fetchPatientHistory(const char* bcn, uint8_t& outSex, uint32_t& outDob, char* outName, size_t nameCap,
                             NdmHistoryPoint* outPts, uint8_t maxPts, uint8_t& outCount);

    // Flush up to NDM_MAX_BATCH_RECORDS from SD queue via POST /api/v1/device/records?fmt=csv
    bool flushPendingBatch(uint8_t& outCleared);

    // Direct single-record upload fallback (used if SD queue is unavailable)
    bool uploadSingleRecord(const NdmAssessmentRecord& rec);

    // Non-blocking background sync worker (call in idle states, respects backoff)
    void runBackgroundSync(uint32_t nowMs);

private:
    WifiManager*     _wifi = nullptr;
    SdCardManager*   _sd = nullptr;
    RtcManager*      _rtc = nullptr;
    const NdmConfig* _cfg = nullptr;

    uint8_t  _retryAttempt = 0;
    uint32_t _nextRetryMs = 0;

    // Static buffers sized for ARIES 256 KB SRAM (no malloc, no String)
    char _bodyBuf[1536];
    char _respBuf[1024];
};

#endif // NDM_CLOUD_SYNC_H
