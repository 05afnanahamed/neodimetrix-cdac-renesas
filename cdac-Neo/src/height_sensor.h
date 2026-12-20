#ifndef NDM_HEIGHT_SENSOR_H
#define NDM_HEIGHT_SENSOR_H

#include <stdint.h>
#include <stdbool.h>
#include "ewma_filter.h"

class HeightSensorDriver {
public:
    bool begin();
    bool isAvailable() const { return _available; }
    void setBedLengthMm(uint16_t bedMm) { _bedLengthMm = bedMm; }

    // Single non-blocking measurement read (returns mm)
    bool readRawMm(uint16_t& outMm);

    // 1-minute non-blocking measurement window
    void startMeasurement(uint32_t nowMs);
    void updateMeasurement(uint32_t nowMs);
    bool isMeasurementDone(uint32_t nowMs) const { return _filter.isComplete(nowMs); }
    uint8_t getProgressPercent(uint32_t nowMs) const { return _filter.progressPercent(nowMs); }
    float getSmoothedMm() const { return _filter.getSmoothed(); }
    float getFinalMm() const { return _filter.getFinalAverage(); }
    uint16_t getValidSamples() const { return _filter.getValidCount(); }
    bool hasValidResult() const { return _filter.hasValidResult(); }

private:
    bool             _available = false;
    uint16_t         _bedLengthMm = 5000; // Prototype max 500.0 cm
    uint32_t         _lastPollMs = 0;
    EwmaWindowFilter _filter;
};

#endif // NDM_HEIGHT_SENSOR_H
