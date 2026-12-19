#ifndef SCALE_DRIVER_H
#define SCALE_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "ui_engine.h"

#define NDM_SCALE_BUFFER_SIZE        15U
#define NDM_SCALE_DEFAULT_CAL_FACTOR 222.45f
#define NDM_SCALE_EWMA_ALPHA         0.20f
#define NDM_SCALE_ACTIVATION_GRAMS   50.0f
#define NDM_SCALE_RANGE_THRESHOLD_G  12.0f
#define NDM_SCALE_STABILITY_DELTA_G  8.0f
#define NDM_SCALE_READ_INTERVAL_MS   100U

typedef struct
{
    float    calibration_factor;
    int32_t  offset_counts;
    float    sample_buffer[NDM_SCALE_BUFFER_SIZE];
    uint8_t  buffer_index;
    uint8_t  buffer_count;
    float    smoothed_grams;
    uint8_t  ewma_stable_count;
    bool     ewma_locked;
    bool     is_locked_state;
    float    locked_weight_kg;
    uint32_t last_read_ms;
    bool     initialized;
} ndm_scale_driver_t;

void ndm_scale_init(ndm_scale_driver_t * drv, float cal_factor);
void ndm_scale_tare(ndm_scale_driver_t * drv);
void ndm_scale_unlock(ndm_scale_driver_t * drv);
void ndm_scale_set_calibration(ndm_scale_driver_t * drv, float new_factor);
bool ndm_scale_read_raw_counts(int32_t * out_counts);
ndm_weight_reading_t ndm_scale_read(ndm_scale_driver_t * drv, uint32_t now_ms);

#endif
