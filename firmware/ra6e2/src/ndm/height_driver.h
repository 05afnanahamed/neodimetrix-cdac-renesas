#ifndef HEIGHT_DRIVER_H
#define HEIGHT_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#define NDM_TOF_BUFFER_SIZE          8U
#define NDM_TOF_MIN_LENGTH_MM        0.0f
#define NDM_TOF_DEFAULT_BED_MM       8000U
#define NDM_TOF_RANGE_THRESHOLD_MM   15.0f
#define NDM_TOF_READ_INTERVAL_MS     200U
#define NDM_TOF_ADDR_7BIT            0x29U

typedef struct
{
    float raw_distance_mm;
    float smoothed_length_cm;
    float stability_range_mm;
    bool  is_valid;
    bool  is_locked;
    int   stable_progress;
} ndm_length_reading_t;

typedef struct
{
    uint16_t bed_length_mm;
    float    sample_buffer[NDM_TOF_BUFFER_SIZE];
    uint8_t  buffer_index;
    uint8_t  buffer_count;
    bool     is_locked_state;
    float    locked_length_cm;
    uint32_t last_read_ms;
    bool     initialized;
} ndm_length_driver_t;

bool ndm_length_init(ndm_length_driver_t * drv, uint16_t bed_length_mm);
void ndm_length_unlock(ndm_length_driver_t * drv);
void ndm_length_set_bed_length(ndm_length_driver_t * drv, uint16_t bed_length_mm);
ndm_length_reading_t ndm_length_read(ndm_length_driver_t * drv, uint32_t now_ms);

#endif
