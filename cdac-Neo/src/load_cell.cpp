#include "load_cell.h"
#include "../include/config.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

bool LoadCellDriver::begin() {
    _cal.count = 0;
    _has500 = false;
    _has1000 = false;
    _filter.init(NDM_WEIGHT_EWMA_ALPHA, 100.0f, (float)NDM_WEIGHT_MAX_G, 600.0f, NDM_MEASURE_WINDOW_MS);
#ifdef ARDUINO
    pinMode(PIN_HX711_SCK, OUTPUT);
    pinMode(PIN_HX711_DT, INPUT);
    digitalWrite(PIN_HX711_SCK, LOW);
    // Wait up to 300ms for HX711 ready
    uint32_t t0 = millis();
    while (!isReady() && (uint32_t)(millis() - t0) < 300UL) {}
    _available = isReady();
    return _available;
#else
    _available = false;
    return false;
#endif
}

bool LoadCellDriver::isReady() {
#ifdef ARDUINO
    return digitalRead(PIN_HX711_DT) == LOW;
#else
    return false;
#endif
}

bool LoadCellDriver::readRaw(int32_t& outRaw) {
#ifdef ARDUINO
    if (!isReady()) return false;
    uint32_t value = 0;
    noInterrupts();
    for (uint8_t i = 0; i < 24; i++) {
        digitalWrite(PIN_HX711_SCK, HIGH);
        value = (value << 1) | (uint32_t)(digitalRead(PIN_HX711_DT) == HIGH ? 1 : 0);
        digitalWrite(PIN_HX711_SCK, LOW);
    }
    // 25th pulse: Channel A, Gain 128
    digitalWrite(PIN_HX711_SCK, HIGH);
    digitalWrite(PIN_HX711_SCK, LOW);
    interrupts();

    if (value & 0x800000UL) {
        value |= 0xFF000000UL; // Sign-extend 24-bit two's complement
    }
    outRaw = (int32_t)value;
    return true;
#else
    (void)outRaw;
    return false;
#endif
}

bool LoadCellDriver::readRawAveraged(uint8_t samples, int32_t& outAvg) {
#ifdef ARDUINO
    int64_t sum = 0;
    uint8_t got = 0;
    uint32_t t0 = millis();
    while (got < samples && (uint32_t)(millis() - t0) < 2500UL) {
        int32_t r = 0;
        if (readRaw(r)) {
            sum += r;
            got++;
        }
    }
    if (got == 0) return false;
    outAvg = (int32_t)(sum / got);
    return true;
#else
    (void)samples; (void)outAvg;
    return false;
#endif
}

bool LoadCellDriver::tareZero() {
    int32_t avg = 0;
    if (!readRawAveraged(10, avg)) return false;
    _zeroOffset = avg;
    return true;
}

bool LoadCellDriver::calibratePoint(float knownGrams) {
    int32_t avg = 0;
    if (!readRawAveraged(10, avg)) return false;
    if (knownGrams > 400.0f && knownGrams < 600.0f) {
        _cal500Raw = avg;
        _has500 = true;
    } else if (knownGrams > 900.0f && knownGrams < 1100.0f) {
        _cal1000Raw = avg;
        _has1000 = true;
    }
    return true;
}

bool LoadCellDriver::finalizeCalibration() {
    if (!_has500 || !_has1000) return false;
    int32_t d500  = _cal500Raw  - _zeroOffset;
    int32_t d1000 = _cal1000Raw - _zeroOffset;
    // Reject non-increasing calibration (e.g. reversed wiring or mechanical binding)
    if (d500 <= 0 || d1000 <= d500) return false;

    _cal.count = 3;
    _cal.counts[0] = 0;     _cal.grams[0] = 0.0f;
    _cal.counts[1] = d500;  _cal.grams[1] = 500.0f;
    _cal.counts[2] = d1000; _cal.grams[2] = 1000.0f;
    return true;
}

void LoadCellDriver::setDefaultSlope(float countsPerGram) {
    if (countsPerGram > 1.0f) _fallbackSlope = countsPerGram;
}

bool LoadCellDriver::countsToGrams(int32_t raw, float& outGrams) const {
    int32_t net = raw - _zeroOffset;
    if (_cal.count >= 2) {
        // Verify strictly increasing table
        for (uint8_t i = 1; i < _cal.count; i++) {
            if (_cal.counts[i] <= _cal.counts[i - 1]) return false;
        }
        if (net <= _cal.counts[0]) {
            outGrams = 0.0f;
            return true;
        }
        for (uint8_t i = 1; i < _cal.count; i++) {
            if (net <= _cal.counts[i] || i == _cal.count - 1) {
                float frac = (float)(net - _cal.counts[i - 1]) /
                             (float)(_cal.counts[i] - _cal.counts[i - 1]);
                outGrams = _cal.grams[i - 1] + frac * (_cal.grams[i] - _cal.grams[i - 1]);
                if (outGrams < 0.0f) outGrams = 0.0f;
                return true;
            }
        }
    }
    outGrams = (float)net / _fallbackSlope;
    if (outGrams < 0.0f) outGrams = 0.0f;
    return true;
}

bool LoadCellDriver::readLiveGrams(float& outGrams) {
    int32_t raw = 0;
    if (!readRaw(raw)) return false;
    return countsToGrams(raw, outGrams);
}

void LoadCellDriver::startMeasurement(uint32_t nowMs) {
    _lastPollMs = nowMs;
    _filter.init(NDM_WEIGHT_EWMA_ALPHA, (float)NDM_WEIGHT_MIN_G, (float)NDM_WEIGHT_MAX_G,
                 600.0f, NDM_MEASURE_WINDOW_MS);
    _filter.start(nowMs);
}

void LoadCellDriver::updateMeasurement(uint32_t nowMs) {
    if (_filter.isComplete(nowMs)) return;
    if ((uint32_t)(nowMs - _lastPollMs) < 100UL) return; // 10 Hz
    _lastPollMs = nowMs;
    float g = 0.0f;
    if (readLiveGrams(g)) {
        _filter.addSample(g, nowMs);
    }
}
