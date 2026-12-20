#include "assessment_manager.h"
#include "../include/config.h"
#include "ndm_fmt.h"
#include "i2c_bus.h"
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#endif

void AssessmentManager::begin() {
#ifdef ARDUINO
    Serial.println("[BOOT] 1. I2C");
    ndmI2cInit();
    Serial.println("[BOOT] 2. SD");
#endif
    _sys.sdOk = _sd.begin();
#ifdef ARDUINO
    Serial.println(_sys.sdOk ? "[BOOT] SD=OK" : "[BOOT] SD=FAIL");
#endif
    _sd.loadConfig(_cfg);
#ifdef ARDUINO
    Serial.println("[BOOT] 3. queue");
#endif
    _sys.pendingUploads = _sd.getPendingCount();

#ifdef ARDUINO
    Serial.println("[BOOT] 4. OLED");
#endif
    _sys.oledOk   = _oled.begin();
#ifdef ARDUINO
    Serial.println("[BOOT] 5. RTC");
#endif
    _sys.rtcOk    = _rtc.begin();
#ifdef ARDUINO
    Serial.println("[BOOT] 6. KEY");
#endif
    _sys.keypadOk = _input.begin();
#ifdef ARDUINO
    Serial.println("[BOOT] 7. HX");
#endif
    _sys.hx711Ok  = _scale.begin();
#ifdef ARDUINO
    Serial.println("[BOOT] 8. TOF");
#endif
    _sys.tofOk    = _height.begin();
#ifdef ARDUINO
    Serial.print("[BOOT] OLED="); Serial.print(_sys.oledOk);
    Serial.print(" RTC="); Serial.print(_sys.rtcOk);
    Serial.print(" KEY="); Serial.print(_sys.keypadOk);
    Serial.print(" HX="); Serial.print(_sys.hx711Ok);
    Serial.print(" TOF="); Serial.println(_sys.tofOk);
#endif

    int32_t zOff = 0;
    LoadCellCalTable cal{};
    if (_sd.loadCalibration(zOff, cal)) {
        _scale.setZeroOffset(zOff);
        _scale.setCalTable(cal);
    }

    _who.initFromSd();
    _sys.espOk = _wifi.begin();
    if (_sys.espOk) {
#ifdef ARDUINO
        Serial.print("[BOOT] Target: "); Serial.print(_cfg.apiHost);
        Serial.print(":"); Serial.println(_cfg.apiPort);
#endif
        bool bOk = _wifi.setBaseUrl(_cfg.apiHost, _cfg.apiPort, _cfg.useTls != 0);
        bool aOk = _wifi.setAuthToken(_cfg.apiToken);
#ifdef ARDUINO
        Serial.print("[BOOT] BASE="); Serial.print(bOk);
        Serial.print(" AUTH="); Serial.println(aOk);
#endif
        _sys.wifiConnected = _wifi.connectWifi(_cfg.wifiSsid, _cfg.wifiPass, 20000UL);
    }
    _cloud.begin(&_wifi, &_sd, &_rtc, &_cfg);
    if (_sys.wifiConnected) {
        _cloud.syncServerTime();
    }

#ifdef ARDUINO
    Serial.print("[BOOT] ESP="); Serial.print(_sys.espOk);
    Serial.print(" WIFI="); Serial.println(_sys.wifiConnected);
    Serial.println("[BOOT] Ready -> ST_WELCOME");
#endif
    transition(ST_WELCOME);
}

void AssessmentManager::transition(NdmState next) {
    _state = next;
    _dirtyUi = true;
}

void AssessmentManager::showNotice(const char* l1, const char* l2, const char* l3, NdmState nextAfterOk) {
    _oled.showMessage(l1, l2, l3, "#:OK");
    _msgNextState = nextAfterOk;
    _state = ST_MESSAGE_WAIT;
    _dirtyUi = false;
}

void AssessmentManager::update(uint32_t nowMs) {
    char key = _input.pollRawKey(nowMs);
#ifdef ARDUINO
    if (key == 0 && Serial.available() > 0) {
        int ch = Serial.read();
        if (ch >= 32 && ch < 127) key = (char)ch;
    }
    static uint32_t s_hbMs = 0;
    if (key != 0) {
        Serial.print("[KEY] "); Serial.println(key);
    }
    if ((uint32_t)(nowMs - s_hbMs) >= 3000UL) {
        s_hbMs = nowMs;
        Serial.print("[LOOP] state="); Serial.println((int)_state);
    }
#endif

    if (_state == ST_WELCOME || _state == ST_INPUT_BCN) {
        _cloud.runBackgroundSync(nowMs);
        _sys.pendingUploads = _sd.getPendingCount();
    }

    switch (_state) {
        case ST_WELCOME: {
            if (_dirtyUi || (uint32_t)(nowMs - _lastUiMs) >= 3000UL) {
                _oled.showWelcome(_sys);
                _lastUiMs = nowMs;
                _dirtyUi = false;
            }
            if (key == '#' && _sys.sdOk) {
                _bcnBuf[0] = '\0';
                _alphaMode = false;
                transition(ST_INPUT_BCN);
            }
            break;
        }

        case ST_INPUT_BCN: {
            if (key != 0) {
                if (key == '#') {
                    char norm[NDM_BCN_MAX_LEN];
                    if (PatientManager::normalizeAndValidateBcn(_bcnBuf, norm, sizeof(norm))) {
                        strncpy(_bcnBuf, norm, sizeof(_bcnBuf) - 1);
                        _optIdx = 0;
                        transition(ST_PATIENT_OPTS);
                    } else {
                        showNotice("INVALID ID", "Use 6-20 chars:", "A-Z, 0-9, -, /", ST_INPUT_BCN);
                    }
                    break;
                } else if (key == '*' && _bcnBuf[0] == '\0') {
                    transition(ST_WELCOME);
                    break;
                } else {
                    _input.handleTextKey(key, _bcnBuf, NDM_BCN_MAX_LEN, _alphaMode, nowMs);
                    _dirtyUi = true;
                }
            }
            if (_dirtyUi) {
                _oled.showBcnInput(_bcnBuf, _alphaMode ? 1 : 0);
                _dirtyUi = false;
            }
            break;
        }

        case ST_PATIENT_OPTS: {
            if (key == 'A') { _optIdx = (_optIdx == 0) ? 2 : (_optIdx - 1); _dirtyUi = true; }
            else if (key == 'B' || key == 'D') { _optIdx = (_optIdx + 1) % 3; _dirtyUi = true; }
            else if (key == '1') { _optIdx = 0; key = '#'; }
            else if (key == '2') { _optIdx = 1; key = '#'; }
            else if (key == '3') { _optIdx = 2; key = '#'; }
            else if (key == '*') { transition(ST_INPUT_BCN); break; }

            if (key == '#') {
                if (_optIdx == 0) handleFetchCloud();
                else if (_optIdx == 1) handleFetchSd();
                else handleLoadToSd();
                break;
            }
            if (_dirtyUi) {
                _oled.showPatientOptions(_bcnBuf, _optIdx);
                _dirtyUi = false;
            }
            break;
        }

        case ST_NEW_PATIENT: {
            if (key != 0) {
                if (key == '*') {
                    if (_newPatField == 0 && _patient.name[0] != '\0') {
                        _input.handleTextKey('*', _patient.name, NDM_NAME_MAX_LEN, _alphaMode, nowMs);
                        _dirtyUi = true;
                    } else if (_newPatField == 2 && _dobBuf[0] != '\0') {
                        _input.handleTextKey('*', _dobBuf, sizeof(_dobBuf), _alphaMode, nowMs);
                        _dirtyUi = true;
                    } else if (_newPatField > 0) {
                        _newPatField--;
                        _dirtyUi = true;
                    } else {
                        transition(ST_PATIENT_OPTS);
                    }
                    break;
                } else if (key == '#') {
                    if (_newPatField == 0) {
                        if (_patient.name[0] == '\0') strcpy(_patient.name, "/");
                        _newPatField = 1;
                        _dirtyUi = true;
                    } else if (_newPatField == 1) {
                        if (_patient.sex != NDM_SEX_MALE && _patient.sex != NDM_SEX_FEMALE) {
                            _patient.sex = NDM_SEX_MALE;
                        }
                        _newPatField = 2;
                        _alphaMode = false;
                        _dirtyUi = true;
                    } else {
                        uint16_t y = 0; uint8_t m = 0, d = 0;
                        if (PatientManager::validateDobString(_dobBuf, y, m, d)) {
                            _patient.dobYear = y;
                            _patient.dobMonth = m;
                            _patient.dobDay = d;
                            _patient.registeredLocally = true;
                            _patient.syncedToCloud = false;
                            _sd.savePatientProfile(_patient);
                            _histCount = 0;
                            transition(ST_PATIENT_READY);
                        } else {
                            showNotice("INVALID DOB", "Enter YYYYMMDD", "e.g. 20260415", ST_NEW_PATIENT);
                        }
                    }
                    break;
                } else {
                    if (_newPatField == 0) {
                        _alphaMode = true;
                        _input.handleTextKey(key, _patient.name, NDM_NAME_MAX_LEN, _alphaMode, nowMs);
                    } else if (_newPatField == 1) {
                        if (key == '1' || key == 'A') _patient.sex = NDM_SEX_MALE;
                        else if (key == '2' || key == 'B') _patient.sex = NDM_SEX_FEMALE;
                    } else if (_newPatField == 2) {
                        bool numOnly = false;
                        _input.handleTextKey(key, _dobBuf, sizeof(_dobBuf), numOnly, nowMs);
                    }
                    _dirtyUi = true;
                }
            }
            if (_dirtyUi) {
                _oled.showNewPatientForm(_bcnBuf, _patient.name, _patient.sex, _dobBuf, _newPatField);
                _dirtyUi = false;
            }
            break;
        }

        case ST_PATIENT_READY: {
            if (_dirtyUi) {
                _oled.showPatientLoaded(_patient, _histCount, _optIdx == 0);
                _dirtyUi = false;
            }
            if (key == '#') {
                _calStep = 0;
                transition(ST_WEIGHT_CAL);
            } else if (key == '*') {
                transition(ST_PATIENT_OPTS);
            }
            break;
        }

        case ST_WEIGHT_CAL: {
            if (key == 'A') {
                _scale.startMeasurement(nowMs);
                transition(ST_WEIGHT_MEASURE);
                break;
            }
            if (key == '#') {
                if (_calStep == 0) {
                    _scale.tareZero();
                    _calStep = 1;
                } else if (_calStep == 1) {
                    _scale.calibratePoint(500.0f);
                    _calStep = 2;
                } else if (_calStep == 2) {
                    _scale.calibratePoint(1000.0f);
                    if (_scale.finalizeCalibration()) {
                        _sd.saveCalibration(_scale.getZeroOffset(), _scale.getCalTable());
                        _calStep = 3;
                    } else {
                        showNotice("CAL ERROR", "Check load cell", "wiring/mount", ST_WEIGHT_CAL);
                        _calStep = 0;
                        break;
                    }
                } else {
                    _scale.startMeasurement(nowMs);
                    transition(ST_WEIGHT_MEASURE);
                    break;
                }
                _dirtyUi = true;
            }
            if (_dirtyUi || (uint32_t)(nowMs - _lastUiMs) >= 350UL) {
                float liveG = 0.0f;
                _scale.readLiveGrams(liveG);
                _oled.showWeightCalStep(_calStep, liveG);
                _lastUiMs = nowMs;
                _dirtyUi = false;
            }
            break;
        }

        case ST_WEIGHT_MEASURE: {
            _scale.updateMeasurement(nowMs);
            if (_scale.isMeasurementDone(nowMs)) {
                if (!_scale.hasValidResult()) {
                    showNotice("WEIGHT ERROR", "No valid weight", "Retry measurement", ST_WEIGHT_CAL);
                } else {
                    float fg = _scale.getFinalGrams();
                    _curRec.weight_g = (fg > 0.0f) ? (uint16_t)(fg + 0.5f) : 0;
                    transition(ST_HEIGHT_PROMPT);
                }
                break;
            }
            if ((uint32_t)(nowMs - _lastUiMs) >= 400UL) {
                char val[22];
                NdmBufWriter w;
                w.init(val, sizeof(val));
                int k100 = (int)(_scale.getSmoothedGrams() * 0.1f);
                w.putStr("Weight: ");
                w.putInt(k100 / 100);
                w.putChar('.');
                w.putUInt((uint32_t)(k100 % 100), 2);
                w.putStr(" kg");
                _oled.showMeasureProgress("MEASURING WEIGHT", "Keep infant still",
                                          _scale.getProgressPercent(nowMs), val, _scale.getValidSamples());
                _lastUiMs = nowMs;
            }
            break;
        }

        case ST_HEIGHT_PROMPT: {
            if (_dirtyUi) {
                _oled.showMessage("LET'S MEASURE HEIGHT", "MOVE THE PANEL TO", "THE BABY'S LEG", "#:Start  *:Back");
                _dirtyUi = false;
            }
            if (key == '#') {
                _height.startMeasurement(nowMs);
                transition(ST_HEIGHT_MEASURE);
            } else if (key == '*') {
                transition(ST_WEIGHT_CAL);
            }
            break;
        }

        case ST_HEIGHT_MEASURE: {
            _height.updateMeasurement(nowMs);
            if (_height.isMeasurementDone(nowMs)) {
                if (!_height.hasValidResult()) {
                    showNotice("HEIGHT ERROR", "No valid height", "Retry measurement", ST_HEIGHT_PROMPT);
                } else {
                    float fm = _height.getFinalMm();
                    _curRec.length_mm = (fm > 0.0f) ? (uint16_t)(fm + 0.5f) : 0;
                    computeClinicalAssessment(nowMs);
                    transition(ST_ZSCORE_SUMMARY);
                }
                break;
            }
            if ((uint32_t)(nowMs - _lastUiMs) >= 400UL) {
                char val[22];
                int cm10 = (int)(_height.getSmoothedMm());
                NdmBufWriter w;
                w.init(val, sizeof(val));
                w.putStr("Height: ");
                w.putInt(cm10 / 10);
                w.putChar('.');
                w.putInt(cm10 % 10);
                w.putStr(" cm");
                _oled.showMeasureProgress("MEASURING HEIGHT", "Hold leg panel steady",
                                          _height.getProgressPercent(nowMs), val, _height.getValidSamples());
                _lastUiMs = nowMs;
            }
            break;
        }

        case ST_ZSCORE_SUMMARY: {
            if (_dirtyUi) {
                _oled.showZScoreSummary(_curRec);
                _dirtyUi = false;
            }
            if (key == '#') transition(ST_GROWTH_CHART);
            else if (key == '*') transition(ST_HEIGHT_PROMPT);
            break;
        }

        case ST_GROWTH_CHART: {
            if (_dirtyUi) {
                _oled.showGrowthChart(_history, _histCount, _curRec.z.whz_x100, _curRec.trend);
                _dirtyUi = false;
            }
            if (key == '#') transition(ST_TREND_ALERT);
            else if (key == '*') transition(ST_ZSCORE_SUMMARY);
            break;
        }

        case ST_TREND_ALERT: {
            if (_dirtyUi) {
                _oled.showTrendAlert(_curRec.trend);
                _dirtyUi = false;
            }
            if (key == '#') {
                commitAndSync();
                transition(ST_SAVE_AND_SYNC);
            } else if (key == '*') {
                transition(ST_GROWTH_CHART);
            }
            break;
        }

        case ST_SAVE_AND_SYNC: {
            if (_dirtyUi) {
                _oled.showSyncStatus("RECORD SAVED", _sd.getPendingCount(),
                                     _curRec.synced ? "Cloud Synced OK" : "Queued Offline");
                _dirtyUi = false;
            }
            if (key == '#') transition(ST_WELCOME);
            break;
        }

        case ST_MESSAGE_WAIT: {
            if (key == '#' || key == '*') transition(_msgNextState);
            break;
        }
    }
}

void AssessmentManager::handleFetchCloud() {
    if (!_sys.wifiConnected) {
        showNotice("NO WI-FI", "Connect WiFi or use", "Option 2: Fetch SD", ST_PATIENT_OPTS);
        return;
    }
    _oled.showMessage("FETCHING CLOUD...", _bcnBuf, "Please wait", "");
    uint8_t sex = NDM_SEX_UNKNOWN;
    uint32_t dob = 0;
    char cname[NDM_NAME_MAX_LEN] = {0};
    uint8_t cnt = 0;
    if (_cloud.fetchPatientHistory(_bcnBuf, sex, dob, cname, sizeof(cname), _history, NDM_MAX_HISTORY, cnt)) {
        if (cnt == 0 && sex == NDM_SEX_UNKNOWN && !_sd.patientExists(_bcnBuf)) {
            memset(&_patient, 0, sizeof(_patient));
            strncpy(_patient.bcn, _bcnBuf, sizeof(_patient.bcn) - 1);
            _newPatField = 0;
            _dobBuf[0] = '\0';
            transition(ST_NEW_PATIENT);
        } else {
            _histCount = cnt;
            _sd.cacheCloudHistory(_bcnBuf, sex, dob, cname, _history, _histCount);
            _sd.loadPatientProfile(_bcnBuf, _patient);
            transition(ST_PATIENT_READY);
        }
    } else {
        showNotice("CLOUD ERROR", "Server unreachable", "Try SD or retry", ST_PATIENT_OPTS);
    }
}

void AssessmentManager::handleFetchSd() {
    if (_sd.loadPatientProfile(_bcnBuf, _patient)) {
        _histCount = _sd.loadPatientHistory(_bcnBuf, _history, NDM_MAX_HISTORY);
        transition(ST_PATIENT_READY);
    } else {
        showNotice("NOT ON SD CARD", "Use Fetch Cloud or", "Register New Patient", ST_NEW_PATIENT);
        memset(&_patient, 0, sizeof(_patient));
        strncpy(_patient.bcn, _bcnBuf, sizeof(_patient.bcn) - 1);
        _newPatField = 0;
        _dobBuf[0] = '\0';
    }
}

void AssessmentManager::handleLoadToSd() {
    if (!_sys.wifiConnected) {
        showNotice("OFFLINE", "WiFi needed to", "preload to SD card", ST_PATIENT_OPTS);
        return;
    }
    _oled.showMessage("PRELOADING TO SD...", _bcnBuf, "Downloading...", "");
    uint8_t sex = NDM_SEX_UNKNOWN;
    uint32_t dob = 0;
    char cname[NDM_NAME_MAX_LEN] = {0};
    uint8_t cnt = 0;
    if (_cloud.fetchPatientHistory(_bcnBuf, sex, dob, cname, sizeof(cname), _history, NDM_MAX_HISTORY, cnt)) {
        if (cnt == 0 && sex == NDM_SEX_UNKNOWN) {
            showNotice("NOT IN CLOUD", "Patient not found", "Register as new?", ST_PATIENT_OPTS);
        } else {
            _sd.cacheCloudHistory(_bcnBuf, sex, dob, cname, _history, cnt);
            if (_sd.patientExists(_bcnBuf)) {
                showNotice("PRELOAD COMPLETE", "Saved to SD card", "Ready for offline", ST_PATIENT_OPTS);
            } else {
                showNotice("SD WRITE ERROR", "Check SD card", "and retry", ST_PATIENT_OPTS);
            }
        }
    } else {
        showNotice("CLOUD ERROR", "Preload failed", "Check network", ST_PATIENT_OPTS);
    }
}

void AssessmentManager::computeClinicalAssessment(uint32_t nowMs) {
    memset(&_curRec.z, 0, sizeof(_curRec.z));
    strncpy(_curRec.bcn, _patient.bcn, sizeof(_curRec.bcn) - 1);
    _curRec.sex = _patient.sex;
    strncpy(_curRec.name, _patient.name, sizeof(_curRec.name) - 1);
    _curRec.dob_yyyymmdd = (uint32_t)_patient.dobYear * 10000UL +
                           (uint32_t)_patient.dobMonth * 100UL +
                           (uint32_t)_patient.dobDay;
    _curRec.mode = 0;
    _curRec.temp_x10 = 32767;
    _curRec.bat_mv = _sys.batMv;
    _curRec.m_ms = nowMs;

    NdmDateTime dt{};
    if (_rtc.readUtc(dt)) {
        _curRec.t_utc = dt.unixUtc;
        _curRec.tq = 2;
        RtcManager::calculateExactAge(_patient.dobYear, _patient.dobMonth, _patient.dobDay,
                                      dt.year, dt.month, dt.day, _curRec.age);
    } else {
        _curRec.t_utc = 0;
        _curRec.tq = 0;
        _curRec.age.valid = false;
    }

    _who.evaluate(_curRec.sex, _curRec.age, _curRec.weight_g, _curRec.length_mm, _curRec.z);
    GrowthTrendEngine::analyze(_curRec, _history, _histCount, _curRec.trend);

    uint16_t fl = 0;
    if (_curRec.z.whzClass == NDM_CLASS_SAM) fl |= NDM_FLAG_SAM;
    if (_curRec.z.whzClass == NDM_CLASS_MAM) fl |= NDM_FLAG_MAM;
    if (_curRec.trend.alertLevel == NDM_ALERT_DANGER) fl |= NDM_FLAG_TREND_DANGER;
    if (_curRec.sex == NDM_SEX_UNKNOWN) fl |= NDM_FLAG_SEX_UNKNOWN;
    _curRec.flags = fl;
}

void AssessmentManager::commitAndSync() {
    uint16_t ep = 0;
    _curRec.seq = _sd.allocateNextSeq(ep);
    _curRec.ep  = ep;
    _sd.appendAssessment(_curRec);
    _sd.enqueuePending(_curRec);

    _curRec.synced = false;
    if (_sys.wifiConnected) {
        uint8_t cleared = 0;
        if (_cloud.flushPendingBatch(cleared) && cleared > 0) {
            _curRec.synced = true;
        } else if (_cloud.uploadSingleRecord(_curRec)) {
            _curRec.synced = true;
        }
    }
    _sys.pendingUploads = _sd.getPendingCount();
}
