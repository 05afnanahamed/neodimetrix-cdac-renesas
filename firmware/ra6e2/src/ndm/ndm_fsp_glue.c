#include "hal_data.h"
#include "r_sci_i2c.h"
#include "ndm/cloud_client.h"
#include "ndm/height_driver.h"
#include "ndm/keypad_driver.h"
#include "ndm/scale_driver.h"
#include "ndm/ui_engine.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Match ra_gen/hal_data.h */
#define NDM_I2C_CTRL            g_i2c0_ctrl
#define NDM_I2C_CFG             g_i2c0_cfg
#define NDM_TIMER_CTRL          g_timer0_ctrl
#define NDM_TIMER_CFG           g_timer0_cfg

#define NDM_DS3231_ADDR_7BIT    0x68U

static uint8_t                     s_pcf_addr      = 0U;
static uint8_t                     s_pcf_out       = 0xFFU;
static bool                        s_pcf_probed    = false;
/* Free GPIOs on EK-RA6E2 (avoids P100/P101 I2C, P108 SWDIO, P109/P110 UART) */
#define PIN_HX711_DT            BSP_IO_PORT_04_PIN_10  /* Arduino D11 */
#define PIN_HX711_SCK           BSP_IO_PORT_01_PIN_04  /* P104 */

/* Direct HX-543 GPIO fallback on Arduino D2..D9 (used if no PCF8574 I2C backpack is found) */
static const bsp_io_port_pin_t s_row_pins[NDM_KEYPAD_ROWS] = {
    BSP_IO_PORT_01_PIN_05, /* D2 - R1 */
    BSP_IO_PORT_03_PIN_02, /* D3 - R2 */
    BSP_IO_PORT_05_PIN_00, /* D4 - R3 */
    BSP_IO_PORT_04_PIN_09  /* D5 - R4 */
};
static const bsp_io_port_pin_t s_col_pins[NDM_KEYPAD_COLS] = {
    BSP_IO_PORT_01_PIN_13, /* D6 - C1 */
    BSP_IO_PORT_00_PIN_08, /* D7 - C2 */
    BSP_IO_PORT_04_PIN_08, /* D8 - C3 */
    BSP_IO_PORT_04_PIN_11  /* D10 - C4 */
};

void ndm_fsp_glue_i2c_callback(i2c_master_callback_args_t * p_args);
void ndm_fsp_glue_timer_callback(timer_callback_args_t * p_args);
uint32_t ndm_millis(void);
void ndm_delay_us(uint32_t us);
bool ndm_i2c_write_bytes(uint8_t addr_7bit, const uint8_t * data, size_t len);
bool ndm_i2c_read_bytes(uint8_t addr_7bit, uint8_t * rx, size_t rx_len);
bool ndm_ds3231_read_datetime(char * date_out, size_t date_len, char * time_out, size_t time_len);
bool ndm_ds3231_write_unix(uint32_t unix_utc);
void ndm_clock_init(void);
void ndm_clock_get_datetime(char * date_out, size_t date_len, char * time_out, size_t time_len);
bool ndm_clock_sync_network(const char * time_url);
bool ndm_i2c_write_read(uint8_t addr_7bit,
                        const uint8_t * tx, size_t tx_len,
                        uint8_t * rx, size_t rx_len);
bool ndm_hx711_dt_is_low(void);
void ndm_hx711_sck_write(bool high);
void ndm_keypad_write_row(uint8_t row, bool high);
bool ndm_keypad_read_col_active(uint8_t col);
bool ndm_da16600_wifi_join(const char * ssid, const char * pass);
bool ndm_da16600_wifi_status(void);
bool ndm_da16600_http_post_json(const char * url,
                                const char * api_key,
                                const char * json_body,
                                uint16_t timeout_ms,
                                int32_t * out_http_code);
bool ndm_da16600_http_get(const char * url,
                          const char * api_key,
                          uint16_t timeout_ms,
                          char * out_buf,
                          size_t out_buf_len,
                          int32_t * out_http_code);
void ndm_uart_on_rx_char(uint8_t ch);

extern void ndm_tick_init(void);
extern uint32_t ndm_tick_get_ms(void);

static volatile i2c_master_event_t g_i2c_event     = I2C_MASTER_EVENT_ABORTED;
static volatile bool               g_i2c_done      = false;
static volatile bool               g_i2c_busy      = false;
static bool                        g_i2c_open      = false;
static bool                        g_timer_open    = false;
static bool                        g_gpio_init     = false;

static void glue_ensure_gpio_init(void)
{
    if (g_gpio_init)
    {
        return;
    }
    g_gpio_init = true;

    (void)R_IOPORT_PinCfg(&g_ioport_ctrl, PIN_HX711_DT,  (uint32_t)IOPORT_CFG_PORT_DIRECTION_INPUT);
    (void)R_IOPORT_PinCfg(&g_ioport_ctrl, PIN_HX711_SCK, (uint32_t)(IOPORT_CFG_PORT_DIRECTION_OUTPUT | IOPORT_CFG_PORT_OUTPUT_LOW));

    for (uint8_t i = 0U; i < NDM_KEYPAD_ROWS; i++)
    {
        (void)R_IOPORT_PinCfg(&g_ioport_ctrl, s_row_pins[i], (uint32_t)(IOPORT_CFG_PORT_DIRECTION_OUTPUT | IOPORT_CFG_PORT_OUTPUT_HIGH));
    }
    for (uint8_t i = 0U; i < NDM_KEYPAD_COLS; i++)
    {
        (void)R_IOPORT_PinCfg(&g_ioport_ctrl, s_col_pins[i], (uint32_t)(IOPORT_CFG_PORT_DIRECTION_INPUT | IOPORT_CFG_PULLUP_ENABLE));
    }
}

void ndm_fsp_glue_i2c_callback(i2c_master_callback_args_t * p_args)
{
    if (NULL != p_args)
    {
        g_i2c_event = p_args->event;
        g_i2c_done  = true;
    }
}

void ndm_fsp_glue_timer_callback(timer_callback_args_t * p_args)
{
    FSP_PARAMETER_NOT_USED(p_args);
}

static void glue_ensure_i2c_open(void)
{
    if (g_i2c_open)
    {
        return;
    }

    fsp_err_t err = R_SCI_I2C_Open(&NDM_I2C_CTRL, &NDM_I2C_CFG);
    if ((FSP_SUCCESS == err) || (FSP_ERR_ALREADY_OPEN == err))
    {
        g_i2c_open = true;
    }
}

static void glue_ensure_timer_open(void)
{
    if (g_timer_open)
    {
        return;
    }

    ndm_tick_init();
    g_timer_open = true;
}

static void i2c_recover_bus(void)
{
    (void)R_SCI_I2C_Close(&NDM_I2C_CTRL);
    R_BSP_SoftwareDelay(2U, BSP_DELAY_UNITS_MILLISECONDS);
    g_i2c_open  = false;
    g_i2c_done  = false;
    g_i2c_event = I2C_MASTER_EVENT_ABORTED;
    g_i2c_busy  = false;
    glue_ensure_i2c_open();
}

static bool i2c_wait_event(i2c_master_event_t expected, uint32_t timeout_ms)
{
    (void)timeout_ms;
    uint32_t timeout = 2000000U;
    while (!g_i2c_done && (timeout > 0U))
    {
        timeout--;
    }
    if (!g_i2c_done)
    {
        i2c_recover_bus();
        return false;
    }
    g_i2c_busy = false;
    return (expected == g_i2c_event);
}

uint32_t ndm_millis(void)
{
    glue_ensure_timer_open();
    return ndm_tick_get_ms();
}

void ndm_delay_us(uint32_t us)
{
    R_BSP_SoftwareDelay(us, BSP_DELAY_UNITS_MICROSECONDS);
}

bool ndm_i2c_write_bytes(uint8_t addr_7bit, const uint8_t * data, size_t len)
{
    glue_ensure_i2c_open();
    if ((NULL == data) || (0U == len) || g_i2c_busy)
    {
        return false;
    }

    if (FSP_SUCCESS != R_SCI_I2C_SlaveAddressSet(&NDM_I2C_CTRL, addr_7bit, I2C_MASTER_ADDR_MODE_7BIT))
    {
        return false;
    }

    g_i2c_busy  = true;
    g_i2c_done  = false;
    g_i2c_event = I2C_MASTER_EVENT_ABORTED;

    if (FSP_SUCCESS != R_SCI_I2C_Write(&NDM_I2C_CTRL, (uint8_t *)data, (uint32_t)len, false))
    {
        i2c_recover_bus();
        return false;
    }

    return i2c_wait_event(I2C_MASTER_EVENT_TX_COMPLETE, 100U);
}

bool ndm_i2c_write_read(uint8_t addr_7bit,
                        const uint8_t * tx, size_t tx_len,
                        uint8_t * rx, size_t rx_len)
{
    glue_ensure_i2c_open();
    if ((NULL == tx) || (0U == tx_len) || (NULL == rx) || (0U == rx_len) || g_i2c_busy)
    {
        return false;
    }

    if (FSP_SUCCESS != R_SCI_I2C_SlaveAddressSet(&NDM_I2C_CTRL, addr_7bit, I2C_MASTER_ADDR_MODE_7BIT))
    {
        return false;
    }

    g_i2c_busy  = true;
    g_i2c_done  = false;
    g_i2c_event = I2C_MASTER_EVENT_ABORTED;

    if (FSP_SUCCESS != R_SCI_I2C_Write(&NDM_I2C_CTRL, (uint8_t *)tx, (uint32_t)tx_len, true))
    {
        i2c_recover_bus();
        return false;
    }

    if (!i2c_wait_event(I2C_MASTER_EVENT_TX_COMPLETE, 100U))
    {
        return false;
    }

    g_i2c_busy  = true;
    g_i2c_done  = false;
    g_i2c_event = I2C_MASTER_EVENT_ABORTED;

    if (FSP_SUCCESS != R_SCI_I2C_Read(&NDM_I2C_CTRL, rx, (uint32_t)rx_len, false))
    {
        i2c_recover_bus();
        return false;
    }

    return i2c_wait_event(I2C_MASTER_EVENT_RX_COMPLETE, 100U);
}

bool ndm_i2c_read_bytes(uint8_t addr_7bit, uint8_t * rx, size_t rx_len)
{
    glue_ensure_i2c_open();
    if ((NULL == rx) || (0U == rx_len) || g_i2c_busy)
    {
        return false;
    }

    if (FSP_SUCCESS != R_SCI_I2C_SlaveAddressSet(&NDM_I2C_CTRL, addr_7bit, I2C_MASTER_ADDR_MODE_7BIT))
    {
        return false;
    }

    g_i2c_busy  = true;
    g_i2c_done  = false;
    g_i2c_event = I2C_MASTER_EVENT_ABORTED;

    if (FSP_SUCCESS != R_SCI_I2C_Read(&NDM_I2C_CTRL, rx, (uint32_t)rx_len, false))
    {
        i2c_recover_bus();
        return false;
    }

    return i2c_wait_event(I2C_MASTER_EVENT_RX_COMPLETE, 100U);
}

static void glue_probe_pcf8574_once(void)
{
    if (s_pcf_probed)
    {
        return;
    }
    s_pcf_probed = true;

    static const uint8_t pcf_addrs[] = {
        0x20U, 0x21U, 0x22U, 0x23U, 0x24U, 0x25U, 0x26U, 0x27U,
        0x38U, 0x39U, 0x3AU, 0x3BU, 0x3DU, 0x3EU, 0x3FU
    };

    for (size_t i = 0U; i < sizeof(pcf_addrs); i++)
    {
        uint8_t dummy = 0xFFU;
        if (ndm_i2c_write_bytes(pcf_addrs[i], &dummy, 1U))
        {
            s_pcf_addr = pcf_addrs[i];
            s_pcf_out  = 0xFFU;
            return;
        }
    }
}

static uint8_t bcd_to_dec(uint8_t bcd)
{
    return (uint8_t)(((bcd >> 4) * 10U) + (bcd & 0x0FU));
}

bool ndm_ds3231_read_datetime(char * date_out, size_t date_len, char * time_out, size_t time_len)
{
    if ((NULL == date_out) || (NULL == time_out) || (date_len < 11U) || (time_len < 9U))
    {
        return false;
    }

    const uint8_t reg = 0x00U;
    uint8_t raw[7] = { 0U };
    if (!ndm_i2c_write_read(NDM_DS3231_ADDR_7BIT, &reg, 1U, raw, sizeof(raw)))
    {
        return false;
    }

    uint8_t sec   = bcd_to_dec(raw[0] & 0x7FU);
    uint8_t min   = bcd_to_dec(raw[1] & 0x7FU);
    uint8_t hour  = bcd_to_dec(raw[2] & 0x3FU);
    uint8_t day   = bcd_to_dec(raw[4] & 0x3FU);
    uint8_t month = bcd_to_dec(raw[5] & 0x1FU);
    uint16_t year = (uint16_t)(2000U + bcd_to_dec(raw[6]));

    snprintf(date_out, date_len, "%04u-%02u-%02u", year, month, day);
    snprintf(time_out, time_len, "%02u:%02u:%02u", hour, min, sec);
    return true;
}

static uint8_t dec_to_bcd(uint8_t dec)
{
    return (uint8_t)(((dec / 10U) << 4) | (dec % 10U));
}

static void unix_to_ist_tm(uint32_t unix_utc,
                           uint16_t * yr, uint8_t * mo, uint8_t * dy,
                           uint8_t * hr, uint8_t * mn, uint8_t * sc)
{
    uint32_t t = unix_utc + 19800U; /* IST = UTC+05:30 */
    *sc = (uint8_t)(t % 60U); t /= 60U;
    *mn = (uint8_t)(t % 60U); t /= 60U;
    *hr = (uint8_t)(t % 24U); t /= 24U;

    uint32_t days = t;
    uint16_t year = 1970U;
    while (1)
    {
        bool leap = ((year % 4U == 0U) && (year % 100U != 0U)) || (year % 400U == 0U);
        uint32_t yd = leap ? 366U : 365U;
        if (days < yd) break;
        days -= yd;
        year++;
    }
    static const uint8_t mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    bool leap = ((year % 4U == 0U) && (year % 100U != 0U)) || (year % 400U == 0U);
    uint8_t month = 1U;
    for (uint8_t m = 0U; m < 12U; m++)
    {
        uint8_t dm = mdays[m] + ((m == 1U && leap) ? 1U : 0U);
        if (days < dm) break;
        days -= dm;
        month++;
    }
    *yr = year;
    *mo = month;
    *dy = (uint8_t)(days + 1U);
}

static uint32_t s_clock_base_unix = 1797693216U; /* 2026-12-19 20:43:36 IST fallback */
static uint32_t s_clock_base_ms   = 0U;
static bool     s_clock_synced    = false;

bool ndm_ds3231_write_unix(uint32_t unix_utc)
{
    uint16_t yr; uint8_t mo, dy, hr, mn, sc;
    unix_to_ist_tm(unix_utc, &yr, &mo, &dy, &hr, &mn, &sc);
    uint8_t pkt[8] = {
        0x00U,
        dec_to_bcd(sc),
        dec_to_bcd(mn),
        dec_to_bcd(hr),
        0x01U,
        dec_to_bcd(dy),
        dec_to_bcd(mo),
        dec_to_bcd((uint8_t)(yr >= 2000U ? (yr - 2000U) : 0U))
    };
    return ndm_i2c_write_bytes(NDM_DS3231_ADDR_7BIT, pkt, sizeof(pkt));
}

void ndm_clock_init(void)
{
    s_clock_base_ms = ndm_millis();
}

static uint32_t clock_current_unix(void)
{
    uint32_t elapsed_s = (ndm_millis() - s_clock_base_ms) / 1000U;
    return s_clock_base_unix + elapsed_s;
}

void ndm_clock_get_datetime(char * date_out, size_t date_len, char * time_out, size_t time_len)
{
    if (!s_clock_synced && ndm_ds3231_read_datetime(date_out, date_len, time_out, time_len))
    {
        return;
    }
    uint16_t yr; uint8_t mo, dy, hr, mn, sc;
    unix_to_ist_tm(clock_current_unix(), &yr, &mo, &dy, &hr, &mn, &sc);
    snprintf(date_out, date_len, "%04u-%02u-%02u", yr, mo, dy);
    snprintf(time_out, time_len, "%02u:%02u:%02u", hr, mn, sc);
}

bool ndm_hx711_dt_is_low(void)
{
    glue_ensure_gpio_init();
    bsp_io_level_t level = BSP_IO_LEVEL_HIGH;
    (void)R_IOPORT_PinRead(&g_ioport_ctrl, PIN_HX711_DT, &level);
    return (BSP_IO_LEVEL_LOW == level);
}

void ndm_hx711_sck_write(bool high)
{
    glue_ensure_gpio_init();
    (void)R_IOPORT_PinWrite(&g_ioport_ctrl, PIN_HX711_SCK, high ? BSP_IO_LEVEL_HIGH : BSP_IO_LEVEL_LOW);
}

void ndm_keypad_write_row(uint8_t row, bool high)
{
    glue_probe_pcf8574_once();
    if (0U != s_pcf_addr)
    {
        if (row < NDM_KEYPAD_ROWS)
        {
            if (high)
            {
                s_pcf_out |= (uint8_t)(1U << row);
            }
            else
            {
                s_pcf_out &= (uint8_t)~(1U << row);
            }
            uint8_t val = (uint8_t)(s_pcf_out | 0xF0U);
            (void)ndm_i2c_write_bytes(s_pcf_addr, &val, 1U);
            if (!high)
            {
                R_BSP_SoftwareDelay(10U, BSP_DELAY_UNITS_MICROSECONDS);
            }
        }
        return;
    }

    glue_ensure_gpio_init();
    if (row < NDM_KEYPAD_ROWS)
    {
        (void)R_IOPORT_PinWrite(&g_ioport_ctrl, s_row_pins[row], high ? BSP_IO_LEVEL_HIGH : BSP_IO_LEVEL_LOW);
        if (!high)
        {
            R_BSP_SoftwareDelay(10U, BSP_DELAY_UNITS_MICROSECONDS);
        }
    }
}

bool ndm_keypad_read_col_active(uint8_t col)
{
    if (col >= NDM_KEYPAD_COLS)
    {
        return false;
    }

    glue_probe_pcf8574_once();
    if (0U != s_pcf_addr)
    {
        uint8_t val = 0xFFU;
        if (!ndm_i2c_read_bytes(s_pcf_addr, &val, 1U))
        {
            return false;
        }
        return (0U == (val & (uint8_t)(1U << (4U + col))));
    }

    glue_ensure_gpio_init();
    bsp_io_level_t level = BSP_IO_LEVEL_HIGH;
    (void)R_IOPORT_PinRead(&g_ioport_ctrl, s_col_pins[col], &level);
    return (BSP_IO_LEVEL_LOW == level);
}

static volatile uint16_t s_rx_head = 0U;
static volatile uint16_t s_rx_tail = 0U;
static uint8_t           s_rx_ring[512];
static bool              s_wifi_ok = false;
static bool              s_is_esp_at = false;
static uint32_t          s_last_sta_ms = 0U;
static int32_t           s_last_http_code = 0;
static char              s_last_at_resp[32] = "";

int32_t ndm_cloud_last_http_code(void)
{
    return s_last_http_code;
}

const char * ndm_cloud_last_at_resp(void)
{
    return s_last_at_resp;
}

void ndm_uart_on_rx_char(uint8_t ch)
{
    uint16_t next = (uint16_t)((s_rx_head + 1U) % sizeof(s_rx_ring));
    if (next != s_rx_tail)
    {
        s_rx_ring[s_rx_head] = ch;
        s_rx_head = next;
    }
}

static void at_flush_rx(void)
{
    s_rx_tail = s_rx_head;
}

static bool at_send_wait(const char * cmd, const char * expect1, const char * expect2, uint32_t timeout_ms, char * resp, size_t resp_len)
{
    at_flush_rx();
    if (NULL != cmd)
    {
        (void)R_SCI_UART_Write(&g_uart0_ctrl, (uint8_t *)cmd, strlen(cmd));
    }

    size_t idx = 0U;
    if (resp && resp_len > 0U) resp[0] = '\0';

    uint32_t start = ndm_millis();
    while ((ndm_millis() - start) < timeout_ms)
    {
        while (s_rx_tail != s_rx_head)
        {
            uint8_t c = s_rx_ring[s_rx_tail];
            s_rx_tail = (uint16_t)((s_rx_tail + 1U) % sizeof(s_rx_ring));
            if (resp && (idx + 1U < resp_len))
            {
                resp[idx++] = (char)c;
                resp[idx] = '\0';
            }
        }
        if (resp && expect1 && (NULL != strstr(resp, expect1)))
        {
            /* Wait briefly for the rest of the line (e.g. status digits after +NWHTCSTATUS:) */
            uint32_t tail_t0 = ndm_millis();
            while ((ndm_millis() - tail_t0) < 150U)
            {
                while (s_rx_tail != s_rx_head)
                {
                    uint8_t c = s_rx_ring[s_rx_tail];
                    s_rx_tail = (uint16_t)((s_rx_tail + 1U) % sizeof(s_rx_ring));
                    if (idx + 1U < resp_len)
                    {
                        resp[idx++] = (char)c;
                        resp[idx] = '\0';
                    }
                    if (c == '\n') return true;
                }
            }
            return true;
        }
        if (resp && expect2 && (NULL != strstr(resp, expect2))) return true;
        if (resp && (NULL != strstr(resp, "ERROR"))) return false;
    }
    return false;
}

bool ndm_da16600_wifi_join(const char * ssid, const char * pass)
{
    if (!ssid || !pass) return false;
    static char resp[256];
    static char cmd[160];

    /* Probe AT module on g_uart0 */
    if (!at_send_wait("AT\r\n", "OK", NULL, 500U, resp, sizeof(resp)))
    {
        s_wifi_ok = false;
        return false;
    }

    /* Try DA16600 first */
    (void)at_send_wait("AT+WFMODE=0\r\n", "OK", NULL, 500U, resp, sizeof(resp));
    snprintf(cmd, sizeof(cmd), "AT+WFJAP=%s,4,1,%s\r\n", ssid, pass);
    if (at_send_wait(cmd, "OK", "+WFJAP:1", 8000U, resp, sizeof(resp)))
    {
        (void)at_send_wait("AT+NWSNTP=1,pool.ntp.org\r\n", "OK", NULL, 1000U, resp, sizeof(resp));
        s_is_esp_at = false;
        s_wifi_ok = true;
        return true;
    }

    /* Fallback: ESP8266 / ESP32 AT */
    (void)at_send_wait("AT+CWMODE=1\r\n", "OK", NULL, 500U, resp, sizeof(resp));
    snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, pass);
    if (at_send_wait(cmd, "OK", "WIFI GOT IP", 10000U, resp, sizeof(resp)))
    {
        s_is_esp_at = true;
        s_wifi_ok = true;
        return true;
    }

    s_wifi_ok = false;
    return false;
}

bool ndm_da16600_wifi_status(void)
{
    uint32_t now = ndm_millis();
    if ((now - s_last_sta_ms) < 10000U)
    {
        return s_wifi_ok;
    }
    s_last_sta_ms = now;

    static char resp[128];
    if (s_is_esp_at)
    {
        s_wifi_ok = at_send_wait("AT+CWJAP?\r\n", "+CWJAP:", "OK", 500U, resp, sizeof(resp));
    }
    else if (s_wifi_ok)
    {
        s_wifi_ok = at_send_wait("AT+WFSTA\r\n", "OK", NULL, 500U, resp, sizeof(resp));
    }
    return s_wifi_ok;
}

bool ndm_da16600_http_post_json(const char * url,
                                const char * api_key,
                                const char * json_body,
                                uint16_t timeout_ms,
                                int32_t * out_http_code)
{
    (void)api_key;
    if (!url || !json_body || !s_wifi_ok)
    {
        if (out_http_code) *out_http_code = -1;
        return false;
    }

    static char resp[256];
    static char cmd[512];

    if (!s_is_esp_at)
    {
        /* DA16600 AT+NWHTC: send raw JSON wrapped in single quotes */
        static char nwhtc_cmd[640];
        snprintf(nwhtc_cmd, sizeof(nwhtc_cmd), "AT+NWHTC=%s,post,'%s'\r\n", url, json_body);
        uint32_t wait_ms = (timeout_ms < 15000U) ? 15000U : timeout_ms;
        bool got_evt = at_send_wait(nwhtc_cmd, "+NWHTCSTATUS:", "+NWHTC:", wait_ms, resp, sizeof(resp));
        const char * st = strstr(resp, "NWHTCSTATUS:");
        if (st)
        {
            snprintf(s_last_at_resp, sizeof(s_last_at_resp), "%s", st);
        }
        else
        {
            size_t rlen = strlen(resp);
            const char * tail = (rlen > 20U) ? &resp[rlen - 20U] : resp;
            snprintf(s_last_at_resp, sizeof(s_last_at_resp), "%s", tail);
        }
        /* Strip CR/LF so it fits cleanly on OLED */
        for (size_t k = 0U; s_last_at_resp[k] != '\0'; k++)
        {
            if (s_last_at_resp[k] == '\r' || s_last_at_resp[k] == '\n')
            {
                s_last_at_resp[k] = '\0';
                break;
            }
        }
        bool ok = got_evt && ((NULL != strstr(resp, "NWHTCSTATUS:0")) ||
                              (NULL != strstr(resp, "200")) ||
                              (NULL != strstr(resp, "201")));
        if (ok) s_last_http_code = 200;
        else if (strstr(resp, "401")) s_last_http_code = 401;
        else if (strstr(resp, "400")) s_last_http_code = 400;
        else if (strstr(resp, "422")) s_last_http_code = 422;
        else if (strstr(resp, "ERROR")) s_last_http_code = -6;
        else s_last_http_code = got_evt ? -5 : -2;
        if (out_http_code) *out_http_code = s_last_http_code;
        return ok;
    }

    /* ESP8266/ESP32 AT HTTPS POST */
    const char * host_start = strstr(url, "://");
    host_start = host_start ? (host_start + 3) : url;
    const char * path_start = strchr(host_start, '/');
    char host[96] = "";
    const char * path = path_start ? path_start : "/";
    size_t hlen = path_start ? (size_t)(path_start - host_start) : strlen(host_start);
    if (hlen >= sizeof(host)) hlen = sizeof(host) - 1U;
    memcpy(host, host_start, hlen);
    host[hlen] = '\0';

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"SSL\",\"%s\",443\r\n", host);
    if (!at_send_wait(cmd, "OK", "ALREADY CONNECTED", timeout_ms, resp, sizeof(resp)))
    {
        s_last_http_code = -3;
        if (out_http_code) *out_http_code = s_last_http_code;
        return false;
    }

    static char http_req[768];
    int req_len = snprintf(http_req, sizeof(http_req),
                           "POST %s HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "%s%s%s"
                           "Content-Type: application/json\r\n"
                           "Content-Length: %u\r\n"
                           "Connection: close\r\n\r\n%s",
                           path, host,
                           (api_key && strlen(api_key) > 0U) ? "Authorization: Bearer " : "",
                           (api_key && strlen(api_key) > 0U) ? api_key : "",
                           (api_key && strlen(api_key) > 0U) ? "\r\n" : "",
                           (unsigned)strlen(json_body), json_body);

    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d\r\n", req_len);
    if (!at_send_wait(cmd, ">", NULL, 2000U, resp, sizeof(resp)))
    {
        (void)at_send_wait("AT+CIPCLOSE\r\n", "OK", NULL, 500U, resp, sizeof(resp));
        if (out_http_code) *out_http_code = -1;
        return false;
    }

    bool ok = at_send_wait(http_req, "200 OK", "201", timeout_ms, resp, sizeof(resp));
    (void)at_send_wait("AT+CIPCLOSE\r\n", "OK", NULL, 500U, resp, sizeof(resp));
    if (ok) s_last_http_code = 200;
    else if (strstr(resp, "401")) s_last_http_code = 401;
    else if (strstr(resp, "422")) s_last_http_code = 422;
    else s_last_http_code = -4;
    if (out_http_code) *out_http_code = s_last_http_code;
    return ok;
}

bool ndm_da16600_http_get(const char * url,
                          const char * api_key,
                          uint16_t timeout_ms,
                          char * out_buf,
                          size_t out_buf_len,
                          int32_t * out_http_code)
{
    (void)api_key;
    if (!url || !out_buf || out_buf_len == 0U || !s_wifi_ok)
    {
        if (out_http_code) *out_http_code = -1;
        return false;
    }

    static char resp[512];
    static char cmd[256];
    uint32_t wait_ms = (timeout_ms < 10000U) ? 10000U : timeout_ms;

    if (!s_is_esp_at)
    {
        snprintf(cmd, sizeof(cmd), "AT+NWHTC=%s,get\r\n", url);
        bool got_evt = at_send_wait(cmd, "+NWHTCSTATUS:", "+NWHTC:", wait_ms, resp, sizeof(resp));
        snprintf(out_buf, out_buf_len, "%s", resp);
        bool ok = got_evt && ((NULL != strstr(resp, "NWHTCSTATUS:0")) || (NULL != strstr(resp, "200")));
        if (out_http_code) *out_http_code = ok ? 200 : -1;
        return ok;
    }

    const char * host_start = strstr(url, "://");
    host_start = host_start ? (host_start + 3) : url;
    const char * path_start = strchr(host_start, '/');
    char host[96] = "";
    const char * path = path_start ? path_start : "/";
    size_t hlen = path_start ? (size_t)(path_start - host_start) : strlen(host_start);
    if (hlen >= sizeof(host)) hlen = sizeof(host) - 1U;
    memcpy(host, host_start, hlen);
    host[hlen] = '\0';

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"SSL\",\"%s\",443\r\n", host);
    if (!at_send_wait(cmd, "OK", "ALREADY CONNECTED", wait_ms, resp, sizeof(resp)))
    {
        if (out_http_code) *out_http_code = -3;
        return false;
    }

    char http_req[256];
    int req_len = snprintf(http_req, sizeof(http_req),
                           "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",
                           path, host);
    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d\r\n", req_len);
    if (!at_send_wait(cmd, ">", NULL, 2000U, resp, sizeof(resp)))
    {
        (void)at_send_wait("AT+CIPCLOSE\r\n", "OK", NULL, 500U, resp, sizeof(resp));
        if (out_http_code) *out_http_code = -1;
        return false;
    }

    bool ok = at_send_wait(http_req, "CLOSED", NULL, wait_ms, resp, sizeof(resp));
    (void)at_send_wait("AT+CIPCLOSE\r\n", "OK", NULL, 500U, resp, sizeof(resp));
    snprintf(out_buf, out_buf_len, "%s", resp);
    if (out_http_code) *out_http_code = ok ? 200 : -1;
    return ok;
}

bool ndm_clock_sync_network(const char * time_url)
{
    if (!s_wifi_ok || !time_url) return false;
    char buf[384] = "";
    int32_t code = -1;
    if (!ndm_da16600_http_get(time_url, NULL, 10000U, buf, sizeof(buf), &code))
    {
        return false;
    }

    /* Extract 10-digit Unix timestamp from HTTP response */
    uint32_t net_unix = 0U;
    for (size_t i = 0U; buf[i] != '\0'; i++)
    {
        if (buf[i] >= '1' && buf[i] <= '9')
        {
            uint32_t val = 0U;
            size_t digits = 0U;
            size_t j = i;
            while (buf[j] >= '0' && buf[j] <= '9' && digits < 10U)
            {
                val = (val * 10U) + (uint32_t)(buf[j] - '0');
                j++;
                digits++;
            }
            if (digits == 10U && val >= 1700000000U)
            {
                net_unix = val;
                break;
            }
        }
    }

    if (net_unix < 1700000000U) return false;

    uint32_t cur_unix = clock_current_unix();
    int32_t drift = (int32_t)net_unix - (int32_t)cur_unix;
    if (!s_clock_synced || drift > 2 || drift < -2)
    {
        s_clock_base_unix = net_unix;
        s_clock_base_ms   = ndm_millis();
        s_clock_synced    = true;
        (void)ndm_ds3231_write_unix(net_unix);
    }
    return true;
}
