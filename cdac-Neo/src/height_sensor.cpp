#include "height_sensor.h"
#include "../include/config.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <Adafruit_VL53L0X.h>
#include "i2c_bus.h"
static Adafruit_VL53L0X s_lox;
#endif

bool HeightSensorDriver::begin() {
    _filter.init(NDM_HEIGHT_EWMA_ALPHA, (float)NDM_LEN_MIN_MM, (float)_bedLengthMm,
                 50.0f, NDM_MEASURE_WINDOW_MS);
#ifdef ARDUINO
    pinMode(PIN_VL53_XSHUT, OUTPUT);
    digitalWrite(PIN_VL53_XSHUT, LOW);
    delay(10);
    digitalWrite(PIN_VL53_XSHUT, HIGH);
    delay(10);

    if (!ndmI2cProbe(Wire, I2C_ADDR_VL53L0X)) {
        _available = false;
        return false;
    }
    _available = s_lox.begin(I2C_ADDR_VL53L0X, false, &Wire);
    return _available;
#else
    _available = false;
    return false;
#endif
}

bool HeightSensorDriver::readRawMm(uint16_t& outMm) {
#ifdef ARDUINO
    if (!_available) return false;
    VL53L0X_RangingMeasurementData_t measure;
    s_lox.rangingTest(&measure, false);
    if (measure.RangeStatus == 4) return false;
    outMm = measure.RangeMilliMeter;
    return true;
#else
    (void)outMm;
    return false;
#endif
}

void HeightSensorDriver::startMeasurement(uint32_t nowMs) {
    _lastPollMs = nowMs;
    _filter.init(NDM_HEIGHT_EWMA_ALPHA, (float)NDM_LEN_MIN_MM, (float)_bedLengthMm,
                 50.0f, NDM_MEASURE_WINDOW_MS);
    _filter.start(nowMs);
}

void HeightSensorDriver::updateMeasurement(uint32_t nowMs) {
    if (_filter.isComplete(nowMs)) return;
    if ((uint32_t)(nowMs - _lastPollMs) < 200UL) return; // 5 Hz
    _lastPollMs = nowMs;
    uint16_t mm = 0;
    if (readRawMm(mm)) {
        _filter.addSample((float)mm, nowMs);
    }
}
