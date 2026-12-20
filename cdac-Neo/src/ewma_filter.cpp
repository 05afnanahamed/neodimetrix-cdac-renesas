#include "ewma_filter.h"
#include <math.h>

void EwmaWindowFilter::init(float alpha, float minValid, float maxValid, float maxStepJump, uint32_t windowMs) {
    _alpha = alpha;
    _minValid = minValid;
    _maxValid = maxValid;
    _maxStepJump = maxStepJump;
    _windowMs = windowMs;
    _started = false;
    _hasEwma = false;
    _ewma = 0.0f;
    _validSum = 0.0f;
    _validCount = 0;
    _rejectedCount = 0;
}

void EwmaWindowFilter::start(uint32_t nowMs) {
    _startMs = nowMs;
    _started = true;
    _hasEwma = false;
    _ewma = 0.0f;
    _validSum = 0.0f;
    _validCount = 0;
    _rejectedCount = 0;
}

bool EwmaWindowFilter::addSample(float raw, uint32_t nowMs) {
    if (!_started) start(nowMs);

    if (isnan(raw) || raw < _minValid || raw > _maxValid) {
        _rejectedCount++;
        return false;
    }

    // Reject sudden physical spikes once EWMA is established
    if (_hasEwma && fabsf(raw - _ewma) > _maxStepJump) {
        _rejectedCount++;
        return false;
    }

    if (!_hasEwma) {
        _ewma = raw;
        _hasEwma = true;
    } else {
        _ewma = (_alpha * raw) + ((1.0f - _alpha) * _ewma);
    }

    _validSum += _ewma;
    _validCount++;
    return true;
}

bool EwmaWindowFilter::isComplete(uint32_t nowMs) const {
    if (!_started) return false;
    return (uint32_t)(nowMs - _startMs) >= _windowMs;
}

uint8_t EwmaWindowFilter::progressPercent(uint32_t nowMs) const {
    if (!_started || _windowMs == 0) return 0;
    uint32_t elapsed = (uint32_t)(nowMs - _startMs);
    if (elapsed >= _windowMs) return 100;
    return (uint8_t)((elapsed * 100UL) / _windowMs);
}

float EwmaWindowFilter::getFinalAverage() const {
    if (_validCount == 0) return 0.0f;
    return _validSum / (float)_validCount;
}

