#ifndef NDM_EWMA_FILTER_H
#define NDM_EWMA_FILTER_H

#include <stdint.h>
#include <stdbool.h>

class EwmaWindowFilter {
public:
    void init(float alpha, float minValid, float maxValid, float maxStepJump, uint32_t windowMs);
    void start(uint32_t nowMs);
    // Feed one raw sample; returns true if accepted as valid
    bool addSample(float raw, uint32_t nowMs);
    bool isComplete(uint32_t nowMs) const;
    uint8_t progressPercent(uint32_t nowMs) const;
    float getSmoothed() const { return _ewma; }
    float getFinalAverage() const;
    uint16_t getValidCount() const { return _validCount; }
    uint16_t getRejectedCount() const { return _rejectedCount; }
    bool hasValidResult() const { return _validCount > 0; }

private:
    float    _alpha = 0.20f;
    float    _minValid = 0.0f;
    float    _maxValid = 10000.0f;
    float    _maxStepJump = 500.0f;
    uint32_t _windowMs = 60000UL;
    uint32_t _startMs = 0;
    bool     _started = false;
    bool     _hasEwma = false;
    float    _ewma = 0.0f;
    float    _validSum = 0.0f;
    uint16_t _validCount = 0;
    uint16_t _rejectedCount = 0;
};

#endif // NDM_EWMA_FILTER_H

