#include "height_driver.h"
#include <stddef.h>
#include <string.h>

extern void ndm_delay_us(uint32_t us);

__attribute__((weak)) bool ndm_i2c_write_bytes(uint8_t addr_7bit, const uint8_t * data, size_t len)
{
    (void)addr_7bit; (void)data; (void)len;
    return false;
}

__attribute__((weak)) bool ndm_i2c_write_read(uint8_t addr_7bit,
                                              const uint8_t * tx, size_t tx_len,
                                              uint8_t * rx, size_t rx_len)
{
    (void)addr_7bit; (void)tx; (void)tx_len; (void)rx; (void)rx_len;
    return false;
}

static uint8_t s_stop_variable = 0x00U;
static ndm_length_reading_t s_last_reading = { 0.0f, 0.0f, 999.0f, false, false, 0 };

static bool tof_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t pkt[2] = { reg, val };
    return ndm_i2c_write_bytes(NDM_TOF_ADDR_7BIT, pkt, sizeof(pkt));
}

static bool tof_read_reg(uint8_t reg, uint8_t * val)
{
    return ndm_i2c_write_read(NDM_TOF_ADDR_7BIT, &reg, 1U, val, 1U);
}

static void reset_buffer(ndm_length_driver_t * drv)
{
    drv->buffer_index = 0U;
    drv->buffer_count = 0U;
    memset(drv->sample_buffer, 0, sizeof(drv->sample_buffer));
}

static void sort_floats(float * arr, uint8_t n)
{
    for (uint8_t i = 1U; i < n; i++)
    {
        float key = arr[i];
        int32_t j = (int32_t)i - 1;
        while ((j >= 0) && (arr[j] > key)) { arr[j + 1] = arr[j]; j--; }
        arr[j + 1] = key;
    }
}

static bool vl53l0x_single_range_mm(uint16_t * out_mm, uint8_t * out_status)
{
    /* Standard Pololu/ST single-shot trigger */
    (void)tof_write_reg(0x80U, 0x01U);
    (void)tof_write_reg(0xFFU, 0x01U);
    (void)tof_write_reg(0x00U, 0x00U);
    (void)tof_write_reg(0x91U, s_stop_variable);
    (void)tof_write_reg(0x00U, 0x01U);
    (void)tof_write_reg(0xFFU, 0x00U);
    (void)tof_write_reg(0x80U, 0x00U);

    if (!tof_write_reg(0x00U, 0x01U)) return false;

    /* Wait up to ~60 ms for SYSRANGE_START bit 0 to clear & RESULT_INTERRUPT_STATUS ready */
    uint8_t irq_status = 0U;
    for (uint8_t tries = 0U; tries < 60U; tries++)
    {
        if (tof_read_reg(0x13U, &irq_status) && (0U != (irq_status & 0x07U)))
        {
            break;
        }
        ndm_delay_us(1000U);
    }

    uint8_t status_byte = 0xFFU;
    if (!tof_read_reg(0x14U, &status_byte)) return false;

    const uint8_t reg_dist = 0x1EU;
    uint8_t raw[2] = { 0U, 0U };
    if (!ndm_i2c_write_read(NDM_TOF_ADDR_7BIT, &reg_dist, 1U, raw, sizeof(raw))) return false;

    (void)tof_write_reg(0x0BU, 0x01U); /* Clear interrupt */

    if (out_status) *out_status = (uint8_t)((status_byte & 0x78U) >> 3);
    if (out_mm)     *out_mm = (uint16_t)(((uint16_t)raw[0] << 8) | (uint16_t)raw[1]);
    return true;
}

bool ndm_length_init(ndm_length_driver_t * drv, uint16_t bed_length_mm)
{
    if (NULL == drv) return false;
    memset(drv, 0, sizeof(*drv));
    drv->bed_length_mm = (bed_length_mm > 0U) ? bed_length_mm : NDM_TOF_DEFAULT_BED_MM;

    uint8_t model_id = 0U;
    if (!tof_read_reg(0xC0U, &model_id) || (0xEEU != model_id))
    {
        drv->initialized = false;
        return false;
    }

    /* Set I2C standard mode & capture stop_variable */
    (void)tof_write_reg(0x88U, 0x00U);
    (void)tof_write_reg(0x80U, 0x01U);
    (void)tof_write_reg(0xFFU, 0x01U);
    (void)tof_write_reg(0x00U, 0x00U);
    (void)tof_read_reg(0x91U, &s_stop_variable);
    (void)tof_write_reg(0x00U, 0x01U);
    (void)tof_write_reg(0xFFU, 0x00U);
    (void)tof_write_reg(0x80U, 0x00U);

    /* Enable 2.8V I/O mode */
    uint8_t vhv = 0U;
    if (tof_read_reg(0x89U, &vhv))
    {
        (void)tof_write_reg(0x89U, (uint8_t)(vhv | 0x01U));
    }

    /* Clear any pending interrupt */
    (void)tof_write_reg(0x0BU, 0x01U);

    /* Lower signal rate limit to 0.10 MCPS (0x000D in 9.7 fixed-point) for long range */
    (void)tof_write_reg(0x44U, 0x00U);
    (void)tof_write_reg(0x45U, 0x0DU);

    drv->initialized = true;
    return true;
}

void ndm_length_unlock(ndm_length_driver_t * drv)
{
    if (NULL == drv) return;
    drv->is_locked_state = false;
    drv->locked_length_cm = 0.0f;
    reset_buffer(drv);
    memset(&s_last_reading, 0, sizeof(s_last_reading));
    s_last_reading.stability_range_mm = 999.0f;
}

void ndm_length_set_bed_length(ndm_length_driver_t * drv, uint16_t bed_length_mm)
{
    if ((NULL != drv) && (bed_length_mm > 0U)) drv->bed_length_mm = bed_length_mm;
}

ndm_length_reading_t ndm_length_read(ndm_length_driver_t * drv, uint32_t now_ms)
{
    ndm_length_reading_t out = { 0.0f, 0.0f, 999.0f, false, false, 0 };
    if (NULL == drv) return out;

    if (drv->is_locked_state)
    {
        out.is_locked = true;
        out.stable_progress = (int)NDM_TOF_BUFFER_SIZE;
        out.smoothed_length_cm = drv->locked_length_cm;
        out.is_valid = true;
        out.stability_range_mm = 0.0f;
        s_last_reading = out;
        return out;
    }

    if ((now_ms - drv->last_read_ms) < NDM_TOF_READ_INTERVAL_MS)
    {
        return s_last_reading;
    }
    drv->last_read_ms = now_ms;

    uint16_t dist_mm = 0U;
    uint8_t range_status = 4U;
    if (!vl53l0x_single_range_mm(&dist_mm, &range_status))
    {
        reset_buffer(drv);
        out.raw_distance_mm = 0.0f;
        out.stable_progress = 0;
        s_last_reading = out;
        return out;
    }

    out.raw_distance_mm = (float)dist_mm;
    if (dist_mm >= 8190U)
    {
        reset_buffer(drv);
        out.stable_progress = 0;
        s_last_reading = out;
        return out;
    }

    float f_dist = (float)dist_mm;

    out.is_valid = true;
    drv->sample_buffer[drv->buffer_index] = f_dist;
    drv->buffer_index = (uint8_t)((drv->buffer_index + 1U) % NDM_TOF_BUFFER_SIZE);
    if (drv->buffer_count < NDM_TOF_BUFFER_SIZE) drv->buffer_count++;
    out.stable_progress = (int)drv->buffer_count;

    float sorted[NDM_TOF_BUFFER_SIZE];
    memcpy(sorted, drv->sample_buffer, sizeof(float) * drv->buffer_count);
    sort_floats(sorted, drv->buffer_count);

    float median_mm = sorted[drv->buffer_count / 2U];
    float range_mm  = sorted[drv->buffer_count - 1U] - sorted[0];
    out.stability_range_mm = range_mm;

    float length_cm = median_mm / 10.0f;
    if ((drv->buffer_count >= NDM_TOF_BUFFER_SIZE) && (range_mm <= NDM_TOF_RANGE_THRESHOLD_MM))
    {
        drv->is_locked_state = true;
        drv->locked_length_cm = length_cm;
        out.is_locked = true;
    }
    out.smoothed_length_cm = length_cm;
    s_last_reading = out;
    return out;
}
