#ifndef UI_ENGINE_H
#define UI_ENGINE_H

#include <stdbool.h>
#include <stdint.h>
#include "height_driver.h"

#define NDM_OLED_WIDTH     128U
#define NDM_OLED_HEIGHT    64U
#define NDM_OLED_FB_BYTES  ((NDM_OLED_WIDTH * NDM_OLED_HEIGHT) / 8U)
#define NDM_OLED_ADDR_7BIT 0x3CU

typedef enum
{
    NDM_UI_STATE_PATIENT_ID = 0,
    NDM_UI_STATE_TARE_PROMPT,
    NDM_UI_STATE_WEIGHING,
    NDM_UI_STATE_MEASURING_LENGTH,
    NDM_UI_STATE_DIAGNOSTIC_SUMMARY
} ndm_ui_state_t;

typedef struct
{
    float smoothed_kg;
    float stability_range_grams;
    bool  is_present;
    bool  is_locked;
    int   stable_progress;
} ndm_weight_reading_t;

typedef struct
{
    uint8_t        fb[NDM_OLED_FB_BYTES];
    ndm_ui_state_t state;
    bool           ready;
} ndm_ui_engine_t;

bool ndm_ui_init(ndm_ui_engine_t * ui);
void ndm_ui_set_state(ndm_ui_engine_t * ui, ndm_ui_state_t state);
ndm_ui_state_t ndm_ui_get_state(const ndm_ui_engine_t * ui);
void ndm_ui_render_baby_splash(ndm_ui_engine_t * ui, const char * date_str, const char * time_str);
void ndm_ui_render_baby_splash_anim(ndm_ui_engine_t * ui, const char * date_str, const char * time_str);
void ndm_ui_render_boot_status(ndm_ui_engine_t * ui, uint8_t pct,
                               const char * tof_st, const char * scale_st,
                               const char * rtc_st, const char * wifi_st);
void ndm_ui_render_id_screen_dt(ndm_ui_engine_t * ui, const char * input_buf,
                                const char * status_msg, const char * dt_short);
void ndm_ui_render_id_screen(ndm_ui_engine_t * ui, const char * input_buf, const char * status_msg);
void ndm_ui_render_reg_step(ndm_ui_engine_t * ui, const char * header, const char * label,
                            const char * input_buf, const char * footer);
void ndm_ui_render_tare_prompt(ndm_ui_engine_t * ui, bool is_zeroed);
void ndm_ui_render_weighing(ndm_ui_engine_t * ui, const ndm_weight_reading_t * w);
void ndm_ui_render_length(ndm_ui_engine_t * ui, const ndm_length_reading_t * l);
void ndm_ui_render_summary(ndm_ui_engine_t * ui, const char * patient_id, float weight_kg,
                           float length_cm, const char * wlz_category, float z_score);
void ndm_ui_render_summary_full(ndm_ui_engine_t * ui, const char * name, const char * bcn,
                                char sex, const char * dob, float weight_kg,
                                float length_cm, const char * wlz_category, float z_score);
void ndm_ui_render_summary_anim(ndm_ui_engine_t * ui, const char * name, const char * bcn,
                                char sex, const char * dob, float weight_kg,
                                float length_cm, const char * wlz_category, float z_score);
void ndm_ui_render_message(ndm_ui_engine_t * ui, const char * title, const char * msg);

#endif
