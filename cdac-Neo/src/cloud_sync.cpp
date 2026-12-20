#include "cloud_sync.h"
#include "../include/config.h"
#include "ndm_fmt.h"
#include <string.h>
#include <stdlib.h>

#ifdef ARDUINO
#include <Arduino.h>
#endif

extern "C" {
#include "nd_proto.h"
}

void CloudSyncManager::begin(WifiManager* wifi, SdCardManager* sd, RtcManager* rtc, const NdmConfig* cfg) {
    _wifi = wifi;
    _sd = sd;
    _rtc = rtc;
    _cfg = cfg;
    _retryAttempt = 0;
    _nextRetryMs = 0;
}

bool CloudSyncManager::syncServerTime() {
    if (!_wifi || !_wifi->isConnected() || !_cfg) return false;
    size_t respLen = 0;
    int status = 0;
    if (!_wifi->httpGet("/api/v1/time", _respBuf, sizeof(_respBuf), respLen, status, 15000UL)) {
#ifdef ARDUINO
        Serial.println("[CLOUD] GET /api/v1/time failed");
#endif
        return false;
    }
#ifdef ARDUINO
    Serial.print("[CLOUD] GET /api/v1/time -> "); Serial.println(status);
#endif
    if (status != 200 || respLen == 0) return false;

    uint32_t unixUtc = (uint32_t)strtoul(_respBuf, nullptr, 10);
    if (unixUtc < 1700000000UL) return false;
    if (_rtc) _rtc->setFromUnixUtc(unixUtc);
    return true;
}

bool CloudSyncManager::fetchPatientHistory(const char* bcn, uint8_t& outSex, uint32_t& outDob, char* outName, size_t nameCap,
                                           NdmHistoryPoint* outPts, uint8_t maxPts, uint8_t& outCount) {
    outCount = 0;
    outSex = NDM_SEX_UNKNOWN;
    outDob = 0;
    if (outName && nameCap > 0) outName[0] = '\0';
    if (!_wifi || !_wifi->isConnected() || !_cfg || !bcn) return false;

    NdmBufWriter bw;
    bw.init(_bodyBuf, sizeof(_bodyBuf));
    bw.putStr("{\"bcn\":\"");
    bw.putStr(bcn);
    bw.putStr("\",\"n\":");
    bw.putUInt(maxPts > 10 ? 10 : maxPts);
    bw.putChar('}');
    if (bw.len == 0) return false;

    size_t respLen = 0;
    int status = 0;
    if (!_wifi->httpPost("/api/v1/device/history?fmt=csv", _bodyBuf, bw.len,
                         _respBuf, sizeof(_respBuf), respLen, status, 15000UL)) {
#ifdef ARDUINO
        Serial.println("[CLOUD] POST /history transport failed");
#endif
        return false;
    }
#ifdef ARDUINO
    Serial.print("[CLOUD] POST /history -> HTTP "); Serial.println(status);
    if (status != 200) Serial.println(_respBuf);
#endif
    if (status != 200) return false;

    if (outName && nameCap > 0) {
        nd_parse_history_profile(_respBuf, respLen, &outDob, outName, nameCap);
    }
    nd_hist_t rawHist[10];
    int n = nd_parse_history_csv(_respBuf, respLen, &outSex, rawHist, 10);
    if (n < 0) return false;

    uint8_t lim = (uint8_t)n;
    if (lim > maxPts) lim = maxPts;
    for (uint8_t i = 0; i < lim; i++) {
        outPts[i].t_utc     = rawHist[i].t;
        outPts[i].weight_g  = rawHist[i].w_g;
        outPts[i].length_mm = rawHist[i].l_mm;
        outPts[i].z_x100    = rawHist[i].z_x100;
        outPts[i].flags     = rawHist[i].fl;
    }
    outCount = lim;
    return true;
}

bool CloudSyncManager::flushPendingBatch(uint8_t& outCleared) {
    outCleared = 0;
    if (!_wifi || !_wifi->isConnected() || !_sd || !_cfg) return false;

    NdmAssessmentRecord batch[NDM_MAX_BATCH_RECORDS];
    uint8_t count = _sd->peekPendingBatch(batch, NDM_MAX_BATCH_RECORDS);
#ifdef ARDUINO
    Serial.print("[CLOUD] flush peek count="); Serial.println(count);
#endif
    if (count == 0) return true;

    nd_record_t recs[NDM_MAX_BATCH_RECORDS];
    uint32_t seqs[NDM_MAX_BATCH_RECORDS];
    for (uint8_t i = 0; i < count; i++) {
        memset(&recs[i], 0, sizeof(recs[i]));
        recs[i].seq     = batch[i].seq;
        recs[i].ep      = batch[i].ep;
        strncpy(recs[i].bcn, batch[i].bcn, sizeof(recs[i].bcn) - 1);
        recs[i].sex     = batch[i].sex;
        recs[i].w_g     = batch[i].weight_g;
        recs[i].l_mm    = batch[i].length_mm;
        recs[i].mode    = batch[i].mode;
        recs[i].tmp_x10 = batch[i].temp_x10;
        recs[i].bat_mv  = batch[i].bat_mv;
        recs[i].z_x100  = batch[i].z.whz_x100;
        recs[i].fl      = batch[i].flags;
        recs[i].t       = batch[i].t_utc;
        recs[i].tq      = batch[i].tq;
        recs[i].m_ms    = batch[i].m_ms;
        strncpy(recs[i].fw, NDM_FW_VERSION, sizeof(recs[i].fw) - 1);
        if (batch[i].name[0]) strncpy(recs[i].name, batch[i].name, sizeof(recs[i].name) - 1);
        recs[i].dob     = batch[i].dob_yyyymmdd;
        seqs[i] = batch[i].seq;
    }

    uint32_t mn = 0;
#ifdef ARDUINO
    mn = millis();
#endif
    size_t bodyLen = nd_build_batch(_bodyBuf, sizeof(_bodyBuf), _cfg->devCode, mn, recs, count);
#ifdef ARDUINO
    Serial.print("[CLOUD] flush bodyLen="); Serial.println((unsigned long)bodyLen);
#endif
    if (bodyLen == 0) return false;

    size_t respLen = 0;
    int status = 0;
    if (!_wifi->httpPost("/api/v1/device/records?fmt=csv", _bodyBuf, bodyLen,
                         _respBuf, sizeof(_respBuf), respLen, status, 15000UL)) {
#ifdef ARDUINO
        Serial.println("[CLOUD] POST /records transport failed");
#endif
        return false;
    }
#ifdef ARDUINO
    Serial.print("[CLOUD] POST /records -> HTTP "); Serial.println(status);
    if (status != 200) Serial.println(_respBuf);
#endif
    if (status != 200) return false;

    nd_ack_t acks[NDM_MAX_BATCH_RECORDS];
    int acked = nd_parse_ack_csv(_respBuf, respLen, seqs, acks, NDM_MAX_BATCH_RECORDS);
#ifdef ARDUINO
    Serial.print("[CLOUD] acked="); Serial.println(acked);
    for (int i = 0; i < acked && i < NDM_MAX_BATCH_RECORDS; i++) {
        Serial.print("[CLOUD] ack["); Serial.print(i);
        Serial.print("] k="); Serial.print(acks[i].k);
        Serial.print(" c="); Serial.println(acks[i].c);
    }
#endif
    if (acked <= 0) return false;

    uint8_t ackCodes[NDM_MAX_BATCH_RECORDS];
    uint8_t reasons[NDM_MAX_BATCH_RECORDS];
    uint8_t nAck = (acked > (int)count) ? count : (uint8_t)acked;
    for (uint8_t i = 0; i < nAck; i++) {
        ackCodes[i] = acks[i].k;
        reasons[i]  = acks[i].c;
    }
    if (_sd->advanceQueueCursor(nAck, ackCodes, reasons)) {
        outCleared = nAck;
        return true;
    }
    return false;
}

bool CloudSyncManager::uploadSingleRecord(const NdmAssessmentRecord& rec) {
    if (!_wifi || !_wifi->isConnected() || !_cfg) return false;

    nd_record_t r;
    memset(&r, 0, sizeof(r));
    r.seq     = rec.seq;
    r.ep      = rec.ep;
    strncpy(r.bcn, rec.bcn, sizeof(r.bcn) - 1);
    r.sex     = rec.sex;
    r.w_g     = rec.weight_g;
    r.l_mm    = rec.length_mm;
    r.mode    = rec.mode;
    r.tmp_x10 = rec.temp_x10;
    r.bat_mv  = rec.bat_mv;
    r.z_x100  = rec.z.whz_x100;
    r.fl      = rec.flags;
    r.t       = rec.t_utc;
    r.tq      = rec.tq;
    r.m_ms    = rec.m_ms;
    strncpy(r.fw, NDM_FW_VERSION, sizeof(r.fw) - 1);
    if (rec.name[0]) strncpy(r.name, rec.name, sizeof(r.name) - 1);
    r.dob     = rec.dob_yyyymmdd;

    uint32_t mn = 0;
#ifdef ARDUINO
    mn = millis();
#endif
    size_t bodyLen = nd_build_batch(_bodyBuf, sizeof(_bodyBuf), _cfg->devCode, mn, &r, 1);
    if (bodyLen == 0) return false;

    size_t respLen = 0;
    int status = 0;
    if (!_wifi->httpPost("/api/v1/device/records?fmt=csv", _bodyBuf, bodyLen,
                         _respBuf, sizeof(_respBuf), respLen, status, 15000UL)) {
#ifdef ARDUINO
        Serial.println("[CLOUD] single POST /records transport failed");
#endif
        return false;
    }
#ifdef ARDUINO
    Serial.print("[CLOUD] single POST /records -> HTTP "); Serial.println(status);
    if (status != 200) Serial.println(_respBuf);
#endif
    if (status != 200) return false;

    uint32_t seq = rec.seq;
    nd_ack_t ack{};
    int acked = nd_parse_ack_csv(_respBuf, respLen, &seq, &ack, 1);
    return (acked == 1 && (ack.k == 0 || ack.k == 1));
}

void CloudSyncManager::runBackgroundSync(uint32_t nowMs) {
    if (!_wifi || !_wifi->isConnected() || !_sd) return;
    if (_sd->getPendingCount() == 0) {
        _retryAttempt = 0;
        return;
    }
    if ((int32_t)(nowMs - _nextRetryMs) < 0) return;

    uint8_t cleared = 0;
    if (flushPendingBatch(cleared)) {
        _retryAttempt = 0;
        _nextRetryMs = nowMs + 2000UL;
    } else {
        static const uint32_t backoffMs[5] = { 10000UL, 20000UL, 60000UL, 180000UL, 600000UL };
        uint8_t idx = (_retryAttempt < 5) ? _retryAttempt : 4;
        _nextRetryMs = nowMs + backoffMs[idx];
        if (_retryAttempt < 5) _retryAttempt++;
    }
}
