#ifndef NDM_ASSESSMENT_MANAGER_H
#define NDM_ASSESSMENT_MANAGER_H

#include "../include/ndm_types.h"
#include "display.h"
#include "input_manager.h"
#include "rtc_manager.h"
#include "sd_card.h"
#include "load_cell.h"
#include "height_sensor.h"
#include "who_zscore.h"
#include "growth_trend.h"
#include "patient_manager.h"
#include "wifi_manager.h"
#include "cloud_sync.h"

enum NdmState : uint8_t {
    ST_WELCOME = 0,
    ST_INPUT_BCN,
    ST_PATIENT_OPTS,
    ST_NEW_PATIENT,
    ST_PATIENT_READY,
    ST_WEIGHT_CAL,
    ST_WEIGHT_MEASURE,
    ST_HEIGHT_PROMPT,
    ST_HEIGHT_MEASURE,
    ST_ZSCORE_SUMMARY,
    ST_GROWTH_CHART,
    ST_TREND_ALERT,
    ST_SAVE_AND_SYNC,
    ST_MESSAGE_WAIT
};

class AssessmentManager {
public:
    void begin();
    void update(uint32_t nowMs);

private:
    NdmState         _state = ST_WELCOME;
    NdmState         _msgNextState = ST_WELCOME;
    NdmConfig        _cfg{};
    NdmSystemStatus  _sys{};
    NdmPatient       _patient{};
    NdmHistoryPoint  _history[NDM_MAX_HISTORY]{};
    uint8_t          _histCount = 0;
    NdmAssessmentRecord _curRec{};

    // Input state buffers
    char     _bcnBuf[NDM_BCN_MAX_LEN]{};
    bool     _alphaMode = false;
    uint8_t  _optIdx = 0;
    uint8_t  _newPatField = 0; // 0=Name, 1=Sex, 2=DOB
    char     _dobBuf[9]{};
    uint8_t  _calStep = 0;     // 0=Tare, 1=500g, 2=1kg, 3=Ready
    uint32_t _lastUiMs = 0;
    bool     _dirtyUi = true;

    // Subsystems
    DisplayManager      _oled;
    InputManager        _input;
    RtcManager          _rtc;
    SdCardManager       _sd;
    LoadCellDriver      _scale;
    HeightSensorDriver  _height;
    WhoZScoreEngine     _who;
    WifiManager         _wifi;
    CloudSyncManager    _cloud;

    void transition(NdmState next);
    void showNotice(const char* l1, const char* l2, const char* l3, NdmState nextAfterOk);
    void handleFetchCloud();
    void handleFetchSd();
    void handleLoadToSd();
    void computeClinicalAssessment(uint32_t nowMs);
    void commitAndSync();
};

#endif // NDM_ASSESSMENT_MANAGER_H
