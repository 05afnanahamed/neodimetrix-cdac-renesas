#include "hal_data.h"
#include "ndm/cloud_client.h"
#include "ndm/height_driver.h"
#include "ndm/keypad_driver.h"
#include "ndm/ram_queue.h"
#include "ndm/scale_driver.h"
#include "ndm/ui_engine.h"
#include "ndm/who_diagnostics.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// External helpers from ndm_fsp_glue.c
extern uint32_t ndm_millis(void);
extern bool ndm_ds3231_read_datetime(char * date_out, size_t date_len, char * time_out, size_t time_len);
extern void ndm_clock_init(void);
extern void ndm_clock_get_datetime(char * date_out, size_t date_len, char * time_out, size_t time_len);
extern bool ndm_clock_sync_network(const char * time_url);
extern void ndm_uart_on_rx_char(uint8_t ch);

#define CLOUD_TIME_URL  "https://neodimetrix-ra6e2.onrender.com/api/v1/time"
extern int32_t ndm_cloud_last_http_code(void);
extern const char * ndm_cloud_last_at_resp(void);

// --- DEVICE & CLOUD CREDENTIALS ---
// Register your device on https://neodimetrix-ra6e2.onrender.com/ (Devices tab)
// and paste the generated Device Token into CLOUD_API_KEY below!
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASS       "YOUR_WIFI_PASS"
#define CLOUD_API_KEY   "YOUR_DEVICE_TOKEN"
#define CLOUD_API_URL   "https://neodimetrix-ra6e2.onrender.com/api/v1/device/records?token=" CLOUD_API_KEY

// --- DRIVER & STATE INSTANCES ---
static ndm_ui_engine_t       s_ui;
static ndm_keypad_driver_t   s_keypad;
static ndm_scale_driver_t    s_scale;
static ndm_length_driver_t   s_length;
static ndm_cloud_client_t    s_cloud;
static ndm_ram_queue_t       s_ram_queue;

static char                  s_patient_id[16]     = "";
static char                  s_patient_dob[12]    = "";
static char                  s_patient_name[16]   = "";
static uint8_t               s_reg_step           = 0U; /* 0=BCN, 1=DOB, 2=NAME */
static bool                  s_patient_is_male    = true;
static uint8_t               s_patient_age_months = 6U;
static float                 s_locked_weight_kg   = 0.0f;
static float                 s_locked_length_cm   = 0.0f;
static ndm_diagnostic_result_t s_diag;

void user_uart_callback(uart_callback_args_t * p_args)
{
    if ((NULL != p_args) && (UART_EVENT_RX_CHAR == p_args->event))
    {
        ndm_uart_on_rx_char((uint8_t)p_args->data);
    }
}

static void uart_log(const char * msg)
{
    if (NULL == msg) return;
    R_SCI_UART_Write(&g_uart0_ctrl, (uint8_t *) msg, strlen(msg));
    R_BSP_SoftwareDelay(2U, BSP_DELAY_UNITS_MILLISECONDS);
}

static void run_silent_ram_sync(uint32_t now_ms)
{
    static uint32_t last_sync_ms = 0U;
    if ((now_ms - last_sync_ms) < 6000U) return;
    last_sync_ms = now_ms;

    if (!ndm_cloud_is_connected(&s_cloud)) return;

    ndm_queued_record_t rec;
    if (ndm_ram_queue_peek(&s_ram_queue, &rec))
    {
        float prev_z = 0.0f;
        float prev_w = 0.0f;
        bool has_prev = ndm_ram_queue_get_baseline(&s_ram_queue, rec.patient_id, &prev_z, &prev_w);
        float delta_z = has_prev ? (rec.z_score - prev_z) : 0.0f;
        const char * traj = "BASELINE";
        if (has_prev)
        {
            if (delta_z <= -0.50f)      traj = "FALTERING";
            else if (delta_z >= 0.50f)  traj = "CATCH_UP";
            else                        traj = "STABLE";
        }

        if (ndm_cloud_upload_record(&s_cloud,
                                    rec.patient_id,
                                    rec.sex,
                                    rec.date,
                                    rec.time,
                                    rec.weight_kg,
                                    rec.length_cm,
                                    rec.z_score,
                                    rec.category,
                                    traj,
                                    delta_z,
                                    rec.weight_velocity_g_month))
        {
            ndm_ram_queue_set_baseline(&s_ram_queue, rec.patient_id, rec.z_score, rec.weight_kg);
            ndm_ram_queue_pop(&s_ram_queue);
            uart_log("[RAM Sync] Uploaded queued record.\r\n");
        }
    }
}

static void commit_bedside_record(void)
{
    char date_str[11] = "2026-12-19";
    char time_str[9]  = "12:00:00";
    ndm_clock_get_datetime(date_str, sizeof(date_str), time_str, sizeof(time_str));
    const char * cat_str  = ndm_acute_status_str(s_diag.current_status);
    const char * traj_str = ndm_trajectory_status_str(s_diag.trajectory);

    static uint32_t uart_seq = 1U;
    int w_grams = (int)(s_locked_weight_kg * 1000.0f + 0.5f);
    int l_mm    = (int)(s_locked_length_cm * 10.0f + 0.5f);
    int z_x100  = (int)(s_diag.current_z_score * 100.0f);
    int sex_num = s_patient_is_male ? 1 : 2;

    ndm_cloud_set_patient_dob(s_patient_dob);
    ndm_cloud_set_patient_name(s_patient_name);

    if (ndm_cloud_is_connected(&s_cloud))
    {
        if (ndm_cloud_upload_record(&s_cloud,
                                    s_patient_id,
                                    s_patient_is_male ? 'M' : 'F',
                                    date_str,
                                    time_str,
                                    s_locked_weight_kg,
                                    s_locked_length_cm,
                                    s_diag.current_z_score,
                                    cat_str,
                                    traj_str,
                                    s_diag.delta_z_score,
                                    s_diag.weight_velocity_g_per_month))
        {
            ndm_ram_queue_set_baseline(&s_ram_queue, s_patient_id, s_diag.current_z_score, s_locked_weight_kg);
            ndm_ui_render_message(&s_ui, "CLOUD SYNC", "Synced OK");
            return;
        }
        else
        {
            char err_msg[24];
            snprintf(err_msg, sizeof(err_msg), "E%d:%s", (int)ndm_cloud_last_http_code(), ndm_cloud_last_at_resp());
            ndm_ui_render_message(&s_ui, "CLOUD NOT SYNCED", err_msg);
            R_BSP_SoftwareDelay(2500U, BSP_DELAY_UNITS_MILLISECONDS);
        }
    }
    else
    {
        ndm_ui_render_message(&s_ui, "CLOUD NOT SYNCED", "ERR: NO WIFI AT");
        R_BSP_SoftwareDelay(1500U, BSP_DELAY_UNITS_MILLISECONDS);
    }

    // No SD card: queue in RAM for background sync + keep baseline in RAM
    ndm_queued_record_t rec;
    memset(&rec, 0, sizeof(rec));
    rec.used = true;
    snprintf(rec.patient_id, sizeof(rec.patient_id), "%s", s_patient_id);
    rec.sex = s_patient_is_male ? 'M' : 'F';
    snprintf(rec.date, sizeof(rec.date), "%s", date_str);
    snprintf(rec.time, sizeof(rec.time), "%s", time_str);
    rec.weight_kg = s_locked_weight_kg;
    rec.length_cm = s_locked_length_cm;
    rec.z_score   = s_diag.current_z_score;
    snprintf(rec.category, sizeof(rec.category), "%s", cat_str);
    rec.weight_velocity_g_month = s_diag.weight_velocity_g_per_month;

    ndm_ram_queue_set_baseline(&s_ram_queue, s_patient_id, s_diag.current_z_score, s_locked_weight_kg);
    if (ndm_ram_queue_push(&s_ram_queue, &rec))
    {
        uart_log("{\"offline\":1}\r\n");
        ndm_ui_render_message(&s_ui, "SAVED (RAM)", "Queued for Sync");
    }
    else
    {
        ndm_ui_render_message(&s_ui, "RAM FULL", "Logged on UART");
    }
}

static void get_short_dt(char * out, size_t len)
{
    char d[11], t[9];
    ndm_clock_get_datetime(d, sizeof(d), t, sizeof(t));
    /* Format: DD/MM HH:MM:SS */
    snprintf(out, len, "%c%c/%c%c %c%c:%c%c:%c%c",
             d[8], d[9], d[5], d[6], t[0], t[1], t[3], t[4], t[6], t[7]);
}

void hal_entry(void)
{
    R_BSP_SoftwareDelay(100U, BSP_DELAY_UNITS_MILLISECONDS);
    R_SCI_UART_Open(&g_uart0_ctrl, &g_uart0_cfg);
    uart_log("\r\n=== NEO DIMETRIX EK-RA6E2 (NO SD CARD) ===\r\n");

    ndm_ram_queue_init(&s_ram_queue);
    ndm_clock_init();
    if (!ndm_ui_init(&s_ui))
    {
        uart_log("[ERR] OLED init failed! Check SDA/SCL (P100/P101) & 0x3C\r\n");
    }

    char d_tmp[11], t_tmp[9];
    ndm_clock_get_datetime(d_tmp, sizeof(d_tmp), t_tmp, sizeof(t_tmp));
    ndm_ui_render_baby_splash_anim(&s_ui, d_tmp, t_tmp);

    ndm_keypad_init(&s_keypad);
    ndm_ui_render_boot_status(&s_ui, 35U, "INIT...", "INIT...", "INIT...", "WAIT");

    bool tof_ok = ndm_length_init(&s_length, NDM_TOF_DEFAULT_BED_MM);
    ndm_ui_render_boot_status(&s_ui, 55U, tof_ok ? "OK" : "ERR", "INIT...", "WAIT", "WAIT");

    ndm_scale_init(&s_scale, NDM_SCALE_DEFAULT_CAL_FACTOR);
    ndm_ui_render_boot_status(&s_ui, 70U, tof_ok ? "OK" : "ERR", "READY", "WAIT", "WAIT");

    bool rtc_ok = ndm_ds3231_read_datetime(d_tmp, sizeof(d_tmp), t_tmp, sizeof(t_tmp));
    ndm_ui_render_boot_status(&s_ui, 85U, tof_ok ? "OK" : "ERR", "READY", rtc_ok ? "OK" : "TIMER", "JOIN...");

    ndm_cloud_init(&s_cloud, WIFI_SSID, WIFI_PASS, CLOUD_API_URL, CLOUD_API_KEY);
    bool wifi_ok = ndm_cloud_is_connected(&s_cloud);
    bool time_ok = wifi_ok ? ndm_clock_sync_network(CLOUD_TIME_URL) : false;
    ndm_clock_get_datetime(d_tmp, sizeof(d_tmp), t_tmp, sizeof(t_tmp));
    ndm_ui_render_baby_splash(&s_ui, d_tmp, t_tmp);
    R_BSP_SoftwareDelay(1000U, BSP_DELAY_UNITS_MILLISECONDS);
    ndm_ui_render_boot_status(&s_ui, 100U, tof_ok ? "OK" : "ERR", "READY",
                              (rtc_ok || time_ok) ? "SYNCED" : "TIMER",
                              wifi_ok ? "ONLINE" : "OFFLINE");
    R_BSP_SoftwareDelay(900U, BSP_DELAY_UNITS_MILLISECONDS);

    ndm_ui_set_state(&s_ui, NDM_UI_STATE_PATIENT_ID);
    char dt_short[18];
    get_short_dt(dt_short, sizeof(dt_short));
    ndm_ui_render_id_screen_dt(&s_ui, s_patient_id, "Sex: M | [A] Toggle", dt_short);

    uint32_t last_ui_ms = 0U;

    while (1)
    {
        uint32_t now_ms = ndm_millis();
        ndm_cloud_maintain_connection(&s_cloud, now_ms);

        ndm_keypad_result_t kp = ndm_keypad_update(&s_keypad, now_ms);
        if (NDM_KEYPAD_NONE != kp.pressed_key)
        {
            char kmsg[24];
            snprintf(kmsg, sizeof(kmsg), "[KEY] %c\r\n", kp.pressed_key);
            uart_log(kmsg);
        }
        ndm_ui_state_t state = ndm_ui_get_state(&s_ui);

        switch (state)
        {
            case NDM_UI_STATE_PATIENT_ID:
            {
                if (0U == s_reg_step) /* Step 0: Birth Cert ID + Gender [A] */
                {
                    static uint32_t last_clk_ui = 0U;
                    char dt_short[18];
                    if (kp.pressed_key == 'A')
                    {
                        s_patient_is_male = !s_patient_is_male;
                        get_short_dt(dt_short, sizeof(dt_short));
                        ndm_ui_render_id_screen_dt(&s_ui, kp.buffer,
                                                   s_patient_is_male ? "Sex: M | [A] Toggle" : "Sex: F | [A] Toggle",
                                                   dt_short);
                    }
                    else if (kp.event == NDM_KEY_EVENT_TYPING || kp.event == NDM_KEY_EVENT_BACKSPACE)
                    {
                        get_short_dt(dt_short, sizeof(dt_short));
                        ndm_ui_render_id_screen_dt(&s_ui, kp.buffer,
                                                   s_patient_is_male ? "Sex: M | [A] Toggle" : "Sex: F | [A] Toggle",
                                                   dt_short);
                    }
                    else if ((now_ms - last_clk_ui) >= 1000U)
                    {
                        last_clk_ui = now_ms;
                        get_short_dt(dt_short, sizeof(dt_short));
                        ndm_ui_render_id_screen_dt(&s_ui, ndm_keypad_get_buffer(&s_keypad),
                                                   s_patient_is_male ? "Sex: M | [A] Toggle" : "Sex: F | [A] Toggle",
                                                   dt_short);
                    }
                    else if (kp.is_submitted && strlen(kp.buffer) >= 6U)
                    {
                        snprintf(s_patient_id, sizeof(s_patient_id), "%s", kp.buffer);
                        ndm_keypad_clear_buffer(&s_keypad);
                        s_reg_step = 1U;
                        ndm_ui_render_reg_step(&s_ui, "2. DATE OF BIRTH", "DOB (DDMMYYYY):", "", "[D]Skip [*]Del [#]OK");
                    }
                    else if (kp.is_submitted && strlen(kp.buffer) > 0U)
                    {
                        ndm_ui_render_id_screen(&s_ui, kp.buffer, "Min 6 digits BCN!");
                    }
                }
                else if (1U == s_reg_step) /* Step 1: Date of Birth */
                {
                    if (kp.event == NDM_KEY_EVENT_TYPING || kp.event == NDM_KEY_EVENT_BACKSPACE)
                    {
                        ndm_ui_render_reg_step(&s_ui, "2. DATE OF BIRTH", "DOB (DDMMYYYY):", kp.buffer, "[D]Skip [*]Del [#]OK");
                    }
                    else if (kp.pressed_key == 'D')
                    {
                        s_patient_dob[0] = '\0';
                        ndm_keypad_clear_buffer(&s_keypad);
                        s_reg_step = 2U;
                        ndm_ui_render_reg_step(&s_ui, "3. BABY NAME", "NAME (2-9, B=Next):", "", "[B]Nxt [D]Skip [#]OK");
                    }
                    else if (kp.is_submitted && strlen(kp.buffer) == 8U)
                    {
                        snprintf(s_patient_dob, sizeof(s_patient_dob), "%c%c%c%c-%c%c-%c%c",
                                 kp.buffer[4], kp.buffer[5], kp.buffer[6], kp.buffer[7],
                                 kp.buffer[2], kp.buffer[3], kp.buffer[0], kp.buffer[1]);
                        ndm_keypad_clear_buffer(&s_keypad);
                        s_reg_step = 2U;
                        ndm_ui_render_reg_step(&s_ui, "3. BABY NAME", "NAME (2-9, B=Next):", "", "[B]Nxt [D]Skip [#]OK");
                    }
                }
                else /* Step 2: Optional Name (multi-tap 2-9, [B] next letter, [*] del, [#] OK, [D] Skip) */
                {
                    static const char * const t9[10] = {
                        " ", "1", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ"
                    };
                    static char last_t9_key = 0;
                    static uint8_t t9_idx = 0U;
                    static uint8_t name_len = 0U;

                    if (kp.pressed_key >= '0' && kp.pressed_key <= '9')
                    {
                        const char * letters = t9[kp.pressed_key - '0'];
                        uint8_t n_letters = (uint8_t)strlen(letters);
                        if (kp.pressed_key == last_t9_key && name_len > 0U)
                        {
                            t9_idx = (uint8_t)((t9_idx + 1U) % n_letters);
                            s_patient_name[name_len - 1U] = letters[t9_idx];
                        }
                        else if (name_len < sizeof(s_patient_name) - 1U)
                        {
                            last_t9_key = kp.pressed_key;
                            t9_idx = 0U;
                            s_patient_name[name_len++] = letters[0];
                            s_patient_name[name_len] = '\0';
                        }
                        ndm_ui_render_reg_step(&s_ui, "3. BABY NAME", "NAME (2-9, B=Next):", s_patient_name, "[B]Nxt [*]Del [#]OK");
                    }
                    else if (kp.pressed_key == 'B')
                    {
                        last_t9_key = 0;
                    }
                    else if (kp.pressed_key == '*')
                    {
                        last_t9_key = 0;
                        if (name_len > 0U)
                        {
                            s_patient_name[--name_len] = '\0';
                        }
                        ndm_ui_render_reg_step(&s_ui, "3. BABY NAME", "NAME (2-9, B=Next):", s_patient_name, "[B]Nxt [*]Del [#]OK");
                    }
                    else if (kp.pressed_key == 'D' || kp.pressed_key == '#')
                    {
                        if (kp.pressed_key == 'D') s_patient_name[0] = '\0';
                        last_t9_key = 0;
                        name_len = 0U;
                        s_reg_step = 0U;
                        ndm_keypad_clear_buffer(&s_keypad);
                        ndm_length_unlock(&s_length);
                        ndm_ui_set_state(&s_ui, NDM_UI_STATE_MEASURING_LENGTH);
                    }
                }

                run_silent_ram_sync(now_ms);
                {
                    static uint32_t last_time_chk = 0U;
                    if (ndm_cloud_is_connected(&s_cloud) && ((now_ms - last_time_chk) >= 300000U))
                    {
                        last_time_chk = now_ms;
                        (void)ndm_clock_sync_network(CLOUD_TIME_URL);
                    }
                }
                break;
            }

            case NDM_UI_STATE_MEASURING_LENGTH:
            {
                ndm_length_reading_t l = ndm_length_read(&s_length, now_ms);
                if ((now_ms - last_ui_ms) >= 200U)
                {
                    last_ui_ms = now_ms;
                    ndm_ui_render_length(&s_ui, &l);
                }

                if (kp.pressed_key == '#' && l.is_locked)
                {
                    s_locked_length_cm = l.smoothed_length_cm;
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_TARE_PROMPT);
                    ndm_ui_render_tare_prompt(&s_ui, false);
                }
                else if (kp.pressed_key == '*')
                {
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_PATIENT_ID);
                    ndm_ui_render_id_screen(&s_ui, ndm_keypad_get_buffer(&s_keypad),
                                            s_patient_is_male ? "Sex: M | [A] Toggle" : "Sex: F | [A] Toggle");
                }
                break;
            }

            case NDM_UI_STATE_TARE_PROMPT:
            {
                if (kp.pressed_key == '#')
                {
                    ndm_scale_tare(&s_scale);
                    ndm_scale_unlock(&s_scale);
                    ndm_ui_render_tare_prompt(&s_ui, true);
                    R_BSP_SoftwareDelay(300U, BSP_DELAY_UNITS_MILLISECONDS);
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_WEIGHING);
                }
                else if (kp.pressed_key == 'D')
                {
                    s_locked_weight_kg = 4.000f; /* Standard 4 kg placeholder when load cell is skipped */
                    ndm_measurement_t m;
                    m.weight_kg  = s_locked_weight_kg;
                    m.length_cm  = s_locked_length_cm;
                    m.is_male    = s_patient_is_male;
                    m.age_months = s_patient_age_months;
                    ndm_patient_history_t hist;
                    memset(&hist, 0, sizeof(hist));
                    s_diag = ndm_evaluate_diagnostics(&m, &hist);
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_DIAGNOSTIC_SUMMARY);
                    ndm_ui_render_summary_anim(&s_ui,
                                               s_patient_name,
                                               s_patient_id,
                                               s_patient_is_male ? 'M' : 'F',
                                               s_patient_dob,
                                               s_locked_weight_kg,
                                               s_locked_length_cm,
                                               ndm_acute_status_str(s_diag.current_status),
                                               s_diag.current_z_score);
                }
                else if (kp.pressed_key == '*')
                {
                    ndm_length_unlock(&s_length);
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_MEASURING_LENGTH);
                }
                break;
            }

            case NDM_UI_STATE_WEIGHING:
            {
                ndm_weight_reading_t w = ndm_scale_read(&s_scale, now_ms);
                if ((now_ms - last_ui_ms) >= 200U)
                {
                    last_ui_ms = now_ms;
                    ndm_ui_render_weighing(&s_ui, &w);
                }

                if (kp.pressed_key == 'D')
                {
                    s_locked_weight_kg = 4.000f; /* Standard 4 kg placeholder when load cell is skipped */
                    ndm_measurement_t m;
                    m.weight_kg  = s_locked_weight_kg;
                    m.length_cm  = s_locked_length_cm;
                    m.is_male    = s_patient_is_male;
                    m.age_months = s_patient_age_months;
                    ndm_patient_history_t hist;
                    memset(&hist, 0, sizeof(hist));
                    s_diag = ndm_evaluate_diagnostics(&m, &hist);
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_DIAGNOSTIC_SUMMARY);
                    ndm_ui_render_summary_anim(&s_ui,
                                               s_patient_name,
                                               s_patient_id,
                                               s_patient_is_male ? 'M' : 'F',
                                               s_patient_dob,
                                               s_locked_weight_kg,
                                               s_locked_length_cm,
                                               ndm_acute_status_str(s_diag.current_status),
                                               s_diag.current_z_score);
                }
                else if (kp.pressed_key == '#' && w.is_locked)
                {
                    s_locked_weight_kg = w.smoothed_kg;

                    ndm_measurement_t m;
                    m.weight_kg  = s_locked_weight_kg;
                    m.length_cm  = s_locked_length_cm;
                    m.is_male    = s_patient_is_male;
                    m.age_months = s_patient_age_months;

                    ndm_patient_history_t hist;
                    memset(&hist, 0, sizeof(hist));
                    if (ndm_ram_queue_get_baseline(&s_ram_queue, s_patient_id, &hist.prev_z_score, &hist.prev_weight_kg))
                    {
                        hist.has_history  = true;
                        hist.days_elapsed = 30U;
                    }

                    s_diag = ndm_evaluate_diagnostics(&m, &hist);

                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_DIAGNOSTIC_SUMMARY);
                    ndm_ui_render_summary_anim(&s_ui,
                                               s_patient_name,
                                               s_patient_id,
                                               s_patient_is_male ? 'M' : 'F',
                                               s_patient_dob,
                                               s_locked_weight_kg,
                                               s_locked_length_cm,
                                               ndm_acute_status_str(s_diag.current_status),
                                               s_diag.current_z_score);
                }
                else if (kp.pressed_key == '*')
                {
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_TARE_PROMPT);
                    ndm_ui_render_tare_prompt(&s_ui, false);
                }
                break;
            }

            case NDM_UI_STATE_DIAGNOSTIC_SUMMARY:
            {
                if (kp.pressed_key == '#')
                {
                    commit_bedside_record();
                    R_BSP_SoftwareDelay(800U, BSP_DELAY_UNITS_MILLISECONDS);
                    memset(s_patient_id, 0, sizeof(s_patient_id));
                    s_patient_dob[0] = '\0';
                    s_patient_name[0] = '\0';
                    s_reg_step = 0U;
                    ndm_keypad_clear_buffer(&s_keypad);
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_PATIENT_ID);
                    ndm_ui_render_id_screen(&s_ui, s_patient_id,
                                            s_patient_is_male ? "Sex: M | [A] Toggle" : "Sex: F | [A] Toggle");
                }
                else if (kp.pressed_key == '*')
                {
                    ndm_scale_unlock(&s_scale);
                    ndm_ui_set_state(&s_ui, NDM_UI_STATE_WEIGHING);
                }
                break;
            }
        }
    }
}
