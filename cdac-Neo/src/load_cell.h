#ifndef NDM_LOAD_CELL_H
#define NDM_LOAD_CELL_H

#include <stdint.h>
#include <stdbool.h>
#include "ewma_filter.h"

#define NDM_CAL_MAX_PTS 6

struct LoadCellCalTable {
    uint8_t count;
    int32_t counts[NDM_CAL_MAX_PTS]; // Net counts (raw - zeroOffset), strictly increasing
    float   grams[NDM_CAL_MAX_PTS];  // Known reference mass in grams
};

class LoadCellDriver {
public:
    bool begin();
    bool isAvailable() const { return _available; }

    // Raw HX711 read (24-bit signed, gain=128)
    bool isReady();
    bool readRaw(int32_t& outRaw);
    bool readRawAveraged(uint8_t samples, int32_t& outAvg);

    // 3-step calibration: Tare 0g -> Cal 500g -> Cal 1000g
    bool tareZero();
    bool calibratePoint(float knownGrams);
    bool finalizeCalibration();
    void setDefaultSlope(float countsPerGram);

    // Safe piecewise-linear conversion (rejects non-increasing tables)
    bool countsToGrams(int32_t raw, float& outGrams) const;
    bool readLiveGrams(float& outGrams);

    // 1-minute non-blocking measurement window
    void startMeasurement(uint32_t nowMs);
    void updateMeasurement(uint32_t nowMs);
    bool isMeasurementDone(uint32_t nowMs) const { return _filter.isComplete(nowMs); }
    uint8_t getProgressPercent(uint32_t nowMs) const { return _filter.progressPercent(nowMs); }
    float getSmoothedGrams() const { return _filter.getSmoothed(); }
    float getFinalGrams() const { return _filter.getFinalAverage(); }
    uint16_t getValidSamples() const { return _filter.getValidCount(); }
    bool hasValidResult() const { return _filter.hasValidResult(); }

    const LoadCellCalTable& getCalTable() const { return _cal; }
    void setCalTable(const LoadCellCalTable& t) { _cal = t; }
    int32_t getZeroOffset() const { return _zeroOffset; }
    void setZeroOffset(int32_t z) { _zeroOffset = z; }

private:
    bool             _available = false;
    int32_t          _zeroOffset = 0;
    float            _fallbackSlope = 197.72f; // From M3/M4 bench baseline
    LoadCellCalTable _cal{};
    int32_t          _cal500Raw = 0;
    int32_t          _cal1000Raw = 0;
    bool             _has500 = false;
    bool             _has1000 = false;
    uint32_t         _lastPollMs = 0;
    EwmaWindowFilter _filter;
};

#endif // NDM_LOAD_CELL_H
