#include "scale_driver.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

__attribute__((weak)) bool ndm_hx711_dt_is_low(void) { return false; }
__attribute__((weak)) void ndm_hx711_sck_write(bool high) { (void)high; }
__attribute__((weak)) void ndm_delay_us(uint32_t us)
{
    volatile uint32_t loops = us * 12U;
    while (loops-- > 0U) { __asm__ volatile ("nop"); }
}

static void reset_buffer(ndm_scale_driver_t * drv)
{
    drv->buffer_index = 0U;
    drv->buffer_count = 0U;
    drv->ewma_stable_count = 0U;
    drv->ewma_locked = false;
    memset(drv->sample_buffer, 0, sizeof(drv->sample_buffer));
}

static bool hx711_read_raw(int32_t * out_counts)
{
    if (!ndm_hx711_dt_is_low()) return false;
    uint32_t value = 0U;
    for (uint8_t i = 0U; i < 24U; i++)
    {
        ndm_hx711_sck_write(true); ndm_delay_us(1U);
        value <<= 1;
        if (!ndm_hx711_dt_is_low()) value |= 1U;
        ndm_hx711_sck_write(false); ndm_delay_us(1U);
    }
    ndm_hx711_sck_write(true); ndm_delay_us(1U);
    ndm_hx711_sck_write(false); ndm_delay_us(1U);
    if (0U != (value & 0x00800000U)) value |= 0xFF000000U;
    *out_counts = (int32_t)value;
    return true;
}

bool ndm_scale_read_raw_counts(int32_t * out_counts)
{
    return (NULL != out_counts) ? hx711_read_raw(out_counts) : false;
}

void ndm_scale_init(ndm_scale_driver_t * drv, float cal_factor)
{
    if (!drv) return;
    memset(drv, 0, sizeof(*drv));
    drv->calibration_factor = (cal_factor != 0.0f) ? cal_factor : NDM_SCALE_DEFAULT_CAL_FACTOR;
    drv->initialized = true;
    ndm_scale_tare(drv);
}

void ndm_scale_tare(ndm_scale_driver_t * drv)
{
    if (!drv) return;
    int64_t sum = 0;
    uint8_t valid = 0U;
    for (uint8_t i = 0U; i < 8U; i++)
    {
        int32_t raw = 0;
        uint32_t guard = 200000U;
        while (!ndm_hx711_dt_is_low() && (guard-- > 0U)) ndm_delay_us(5U);
        if (hx711_read_raw(&raw)) { sum += raw; valid++; }
    }
    if (valid > 0U) drv->offset_counts = (int32_t)(sum / (int64_t)valid);
    drv->smoothed_grams = 0.0f;
    drv->is_locked_state = false;
    drv->locked_weight_kg = 0.0f;
    reset_buffer(drv);
}

static ndm_weight_reading_t s_last_weight = { 0.0f, 999.0f, false, false, 0 };

void ndm_scale_unlock(ndm_scale_driver_t * drv)
{
    if (!drv) return;
    drv->is_locked_state = false;
    drv->locked_weight_kg = 0.0f;
    reset_buffer(drv);
    memset(&s_last_weight, 0, sizeof(s_last_weight));
    s_last_weight.stability_range_grams = 999.0f;
}

void ndm_scale_set_calibration(ndm_scale_driver_t * drv, float new_factor)
{
    if (drv && (new_factor != 0.0f)) drv->calibration_factor = new_factor;
}

ndm_weight_reading_t ndm_scale_read(ndm_scale_driver_t * drv, uint32_t now_ms)
{
    ndm_weight_reading_t out = { 0.0f, 999.0f, false, false, 0 };
    if (!drv) return out;

    out.is_locked = drv->is_locked_state;
    out.stable_progress = (int)drv->buffer_count;

    if (drv->is_locked_state)
    {
        out.smoothed_kg = drv->locked_weight_kg;
        out.is_present = true;
        out.stability_range_grams = 0.0f;
        return out;
    }

    if ((now_ms - drv->last_read_ms) < NDM_SCALE_READ_INTERVAL_MS) return s_last_weight;
    drv->last_read_ms = now_ms;

    int32_t counts = 0;
    if (!hx711_read_raw(&counts)) return s_last_weight;

    float grams = (float)(counts - drv->offset_counts) / drv->calibration_factor;
    if (grams < 0.0f) grams = 0.0f;

    if (grams < NDM_SCALE_ACTIVATION_GRAMS)
    {
        drv->smoothed_grams = 0.0f;
        drv->is_locked_state = false;
        reset_buffer(drv);
        out.stable_progress = 0;
        return out;
    }

    out.is_present = true;
    drv->smoothed_grams = (0.0f == drv->smoothed_grams)
        ? grams
        : ((NDM_SCALE_EWMA_ALPHA * grams) + ((1.0f - NDM_SCALE_EWMA_ALPHA) * drv->smoothed_grams));

    if (fabsf(grams - drv->smoothed_grams) <= NDM_SCALE_STABILITY_DELTA_G)
    {
        if (drv->ewma_stable_count < NDM_SCALE_BUFFER_SIZE) drv->ewma_stable_count++;
    }
    else
    {
        drv->ewma_stable_count = 0U;
    }
    drv->ewma_locked = (drv->ewma_stable_count >= NDM_SCALE_BUFFER_SIZE);

    drv->sample_buffer[drv->buffer_index] = grams;
    drv->buffer_index = (uint8_t)((drv->buffer_index + 1U) % NDM_SCALE_BUFFER_SIZE);
    if (drv->buffer_count < NDM_SCALE_BUFFER_SIZE) drv->buffer_count++;
    out.stable_progress = (int)drv->buffer_count;

    float min_v = drv->sample_buffer[0], max_v = drv->sample_buffer[0];
    for (uint8_t i = 1U; i < drv->buffer_count; i++)
    {
        if (drv->sample_buffer[i] < min_v) min_v = drv->sample_buffer[i];
        if (drv->sample_buffer[i] > max_v) max_v = drv->sample_buffer[i];
    }

    float range_g = max_v - min_v;
    out.stability_range_grams = range_g;

    float weight_kg = drv->smoothed_grams / 1000.0f;
    if ((drv->buffer_count >= NDM_SCALE_BUFFER_SIZE) && (range_g <= NDM_SCALE_RANGE_THRESHOLD_G))
    {
        drv->is_locked_state = true;
        drv->locked_weight_kg = weight_kg;
        out.is_locked = true;
    }
    out.smoothed_kg = weight_kg;
    s_last_weight = out;
    return out;
}
