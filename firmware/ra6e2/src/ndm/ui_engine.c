#include "ndm/ui_engine.h"
#include <stdio.h>
#include <string.h>

extern void ndm_delay_us(uint32_t us);
extern bool ndm_i2c_write_bytes(uint8_t addr_7bit, const uint8_t * data, size_t len);

/* 5x7 ASCII font table: 0x20 (space) .. 0x7E (~) */
static const uint8_t s_font5x7[][5] = {
    { 0x00U, 0x00U, 0x00U, 0x00U, 0x00U }, /* ' ' 0x20 */
    { 0x00U, 0x00U, 0x5FU, 0x00U, 0x00U }, /* '!' */
    { 0x00U, 0x07U, 0x00U, 0x07U, 0x00U }, /* '"' */
    { 0x14U, 0x7FU, 0x14U, 0x7FU, 0x14U }, /* '#' */
    { 0x24U, 0x2AU, 0x7FU, 0x2AU, 0x12U }, /* '$' */
    { 0x23U, 0x13U, 0x08U, 0x64U, 0x62U }, /* '%' */
    { 0x36U, 0x49U, 0x55U, 0x22U, 0x50U }, /* '&' */
    { 0x00U, 0x05U, 0x03U, 0x00U, 0x00U }, /* '\'' */
    { 0x00U, 0x1CU, 0x22U, 0x41U, 0x00U }, /* '(' */
    { 0x00U, 0x41U, 0x22U, 0x1CU, 0x00U }, /* ')' */
    { 0x14U, 0x08U, 0x3EU, 0x08U, 0x14U }, /* '*' */
    { 0x08U, 0x08U, 0x3EU, 0x08U, 0x08U }, /* '+' */
    { 0x00U, 0x50U, 0x30U, 0x00U, 0x00U }, /* ',' */
    { 0x08U, 0x08U, 0x08U, 0x08U, 0x08U }, /* '-' */
    { 0x00U, 0x60U, 0x60U, 0x00U, 0x00U }, /* '.' */
    { 0x20U, 0x10U, 0x08U, 0x04U, 0x02U }, /* '/' */
    { 0x3EU, 0x51U, 0x49U, 0x45U, 0x3EU }, /* '0' */
    { 0x00U, 0x42U, 0x7FU, 0x40U, 0x00U }, /* '1' */
    { 0x42U, 0x61U, 0x51U, 0x49U, 0x46U }, /* '2' */
    { 0x21U, 0x41U, 0x45U, 0x4BU, 0x31U }, /* '3' */
    { 0x18U, 0x14U, 0x12U, 0x7FU, 0x10U }, /* '4' */
    { 0x27U, 0x45U, 0x45U, 0x45U, 0x39U }, /* '5' */
    { 0x3CU, 0x4AU, 0x49U, 0x49U, 0x30U }, /* '6' */
    { 0x01U, 0x71U, 0x09U, 0x05U, 0x03U }, /* '7' */
    { 0x36U, 0x49U, 0x49U, 0x49U, 0x36U }, /* '8' */
    { 0x06U, 0x49U, 0x49U, 0x29U, 0x1EU }, /* '9' */
    { 0x00U, 0x36U, 0x36U, 0x00U, 0x00U }, /* ':' */
    { 0x00U, 0x56U, 0x36U, 0x00U, 0x00U }, /* ';' */
    { 0x08U, 0x14U, 0x22U, 0x41U, 0x00U }, /* '<' */
    { 0x14U, 0x14U, 0x14U, 0x14U, 0x14U }, /* '=' */
    { 0x00U, 0x41U, 0x22U, 0x14U, 0x08U }, /* '>' */
    { 0x02U, 0x01U, 0x51U, 0x09U, 0x06U }, /* '?' */
    { 0x32U, 0x49U, 0x79U, 0x41U, 0x3EU }, /* '@' */
    { 0x7EU, 0x11U, 0x11U, 0x11U, 0x7EU }, /* 'A' */
    { 0x7FU, 0x49U, 0x49U, 0x49U, 0x36U }, /* 'B' */
    { 0x3EU, 0x41U, 0x41U, 0x41U, 0x22U }, /* 'C' */
    { 0x7FU, 0x41U, 0x41U, 0x22U, 0x1CU }, /* 'D' */
    { 0x7FU, 0x49U, 0x49U, 0x49U, 0x41U }, /* 'E' */
    { 0x7FU, 0x09U, 0x09U, 0x09U, 0x01U }, /* 'F' */
    { 0x3EU, 0x41U, 0x49U, 0x49U, 0x7AU }, /* 'G' */
    { 0x7FU, 0x08U, 0x08U, 0x08U, 0x7FU }, /* 'H' */
    { 0x00U, 0x41U, 0x7FU, 0x41U, 0x00U }, /* 'I' */
    { 0x20U, 0x40U, 0x41U, 0x3FU, 0x01U }, /* 'J' */
    { 0x7FU, 0x08U, 0x14U, 0x22U, 0x41U }, /* 'K' */
    { 0x7FU, 0x40U, 0x40U, 0x40U, 0x40U }, /* 'L' */
    { 0x7FU, 0x02U, 0x0CU, 0x02U, 0x7FU }, /* 'M' */
    { 0x7FU, 0x04U, 0x08U, 0x10U, 0x7FU }, /* 'N' */
    { 0x3EU, 0x41U, 0x41U, 0x41U, 0x3EU }, /* 'O' */
    { 0x7FU, 0x09U, 0x09U, 0x09U, 0x06U }, /* 'P' */
    { 0x3EU, 0x41U, 0x51U, 0x21U, 0x5EU }, /* 'Q' */
    { 0x7FU, 0x09U, 0x19U, 0x29U, 0x46U }, /* 'R' */
    { 0x46U, 0x49U, 0x49U, 0x49U, 0x31U }, /* 'S' */
    { 0x01U, 0x01U, 0x7FU, 0x01U, 0x01U }, /* 'T' */
    { 0x3FU, 0x40U, 0x40U, 0x40U, 0x3FU }, /* 'U' */
    { 0x1FU, 0x20U, 0x40U, 0x20U, 0x1FU }, /* 'V' */
    { 0x3FU, 0x40U, 0x38U, 0x40U, 0x3FU }, /* 'W' */
    { 0x63U, 0x14U, 0x08U, 0x14U, 0x63U }, /* 'X' */
    { 0x07U, 0x08U, 0x70U, 0x08U, 0x07U }, /* 'Y' */
    { 0x61U, 0x51U, 0x49U, 0x45U, 0x43U }, /* 'Z' */
    { 0x00U, 0x7FU, 0x41U, 0x41U, 0x00U }, /* '[' */
    { 0x02U, 0x04U, 0x08U, 0x10U, 0x20U }, /* '\\' */
    { 0x00U, 0x41U, 0x41U, 0x7FU, 0x00U }, /* ']' */
    { 0x04U, 0x02U, 0x01U, 0x02U, 0x04U }, /* '^' */
    { 0x40U, 0x40U, 0x40U, 0x40U, 0x40U }, /* '_' */
    { 0x00U, 0x03U, 0x05U, 0x00U, 0x00U }, /* '`' */
    { 0x20U, 0x54U, 0x54U, 0x54U, 0x78U }, /* 'a' */
    { 0x7FU, 0x48U, 0x44U, 0x44U, 0x38U }, /* 'b' */
    { 0x38U, 0x44U, 0x44U, 0x44U, 0x20U }, /* 'c' */
    { 0x38U, 0x44U, 0x44U, 0x48U, 0x7FU }, /* 'd' */
    { 0x38U, 0x54U, 0x54U, 0x54U, 0x18U }, /* 'e' */
    { 0x08U, 0x7EU, 0x09U, 0x01U, 0x02U }, /* 'f' */
    { 0x0CU, 0x52U, 0x52U, 0x52U, 0x3EU }, /* 'g' */
    { 0x7FU, 0x08U, 0x04U, 0x04U, 0x78U }, /* 'h' */
    { 0x00U, 0x44U, 0x7DU, 0x40U, 0x00U }, /* 'i' */
    { 0x20U, 0x40U, 0x44U, 0x3DU, 0x00U }, /* 'j' */
    { 0x7FU, 0x10U, 0x28U, 0x44U, 0x00U }, /* 'k' */
    { 0x00U, 0x41U, 0x7FU, 0x40U, 0x00U }, /* 'l' */
    { 0x7CU, 0x04U, 0x18U, 0x04U, 0x78U }, /* 'm' */
    { 0x7CU, 0x08U, 0x04U, 0x04U, 0x78U }, /* 'n' */
    { 0x38U, 0x44U, 0x44U, 0x44U, 0x38U }, /* 'o' */
    { 0x7CU, 0x14U, 0x14U, 0x14U, 0x08U }, /* 'p' */
    { 0x08U, 0x14U, 0x14U, 0x18U, 0x7CU }, /* 'q' */
    { 0x7CU, 0x08U, 0x04U, 0x04U, 0x08U }, /* 'r' */
    { 0x48U, 0x54U, 0x54U, 0x54U, 0x20U }, /* 's' */
    { 0x04U, 0x3FU, 0x44U, 0x40U, 0x20U }, /* 't' */
    { 0x3CU, 0x40U, 0x40U, 0x20U, 0x7CU }, /* 'u' */
    { 0x1CU, 0x20U, 0x40U, 0x20U, 0x1CU }, /* 'v' */
    { 0x3CU, 0x40U, 0x30U, 0x40U, 0x3CU }, /* 'w' */
    { 0x44U, 0x28U, 0x10U, 0x28U, 0x44U }, /* 'x' */
    { 0x0CU, 0x50U, 0x50U, 0x50U, 0x3CU }, /* 'y' */
    { 0x44U, 0x64U, 0x54U, 0x4CU, 0x44U }, /* 'z' */
    { 0x00U, 0x08U, 0x36U, 0x41U, 0x00U }, /* '{' */
    { 0x00U, 0x00U, 0x7FU, 0x00U, 0x00U }, /* '|' */
    { 0x00U, 0x41U, 0x36U, 0x08U, 0x00U }, /* '}' */
    { 0x08U, 0x08U, 0x2AU, 0x1CU, 0x08U }  /* '~' */
};

static void fb_clear(ndm_ui_engine_t * ui) { memset(ui->fb, 0, sizeof(ui->fb)); }

static void fb_pixel(ndm_ui_engine_t * ui, int32_t x, int32_t y, bool on)
{
    if ((x < 0) || (x >= (int32_t)NDM_OLED_WIDTH) || (y < 0) || (y >= (int32_t)NDM_OLED_HEIGHT)) return;
    uint32_t idx = (uint32_t)x + (((uint32_t)y >> 3) * NDM_OLED_WIDTH);
    uint8_t mask = (uint8_t)(1U << ((uint32_t)y & 7U));
    if (on) ui->fb[idx] |= mask; else ui->fb[idx] &= (uint8_t)~mask;
}

static void fb_hline(ndm_ui_engine_t * ui, int32_t x, int32_t y, int32_t w)
{
    for (int32_t i = 0; i < w; i++) fb_pixel(ui, x + i, y, true);
}

static void fb_rect(ndm_ui_engine_t * ui, int32_t x, int32_t y, int32_t w, int32_t h)
{
    fb_hline(ui, x, y, w); fb_hline(ui, x, y + h - 1, w);
    for (int32_t i = 0; i < h; i++) { fb_pixel(ui, x, y + i, true); fb_pixel(ui, x + w - 1, y + i, true); }
}

static void fb_fill_rect_val(ndm_ui_engine_t * ui, int32_t x, int32_t y, int32_t w, int32_t h, bool on)
{
    for (int32_t dy = 0; dy < h; dy++)
        for (int32_t dx = 0; dx < w; dx++)
            fb_pixel(ui, x + dx, y + dy, on);
}

static void fb_fill_rect(ndm_ui_engine_t * ui, int32_t x, int32_t y, int32_t w, int32_t h)
{
    fb_fill_rect_val(ui, x, y, w, h, true);
}

static void fb_char_ex(ndm_ui_engine_t * ui, int32_t x, int32_t y, char ch, uint8_t scale, bool on)
{
    if (scale == 0U) scale = 1U;
    uint8_t u = (uint8_t)ch;
    const uint8_t * glyph;

    if ((u >= 0x20U) && (u <= 0x7EU))
    {
        glyph = s_font5x7[u - 0x20U];
    }
    else
    {
        static const uint8_t fallback[5] = { 0x7FU, 0x41U, 0x41U, 0x41U, 0x7FU };
        glyph = fallback;
    }

    for (uint8_t col = 0; col < 5U; col++)
        for (uint8_t row = 0; row < 7U; row++)
            if (glyph[col] & (1U << row))
                fb_fill_rect_val(ui,
                                 x + (int32_t)(col * scale),
                                 y + (int32_t)(row * scale),
                                 (int32_t)scale,
                                 (int32_t)scale,
                                 on);
}

static void fb_text(ndm_ui_engine_t * ui, int32_t x, int32_t y, const char * s, uint8_t scale)
{
    if (NULL == s) return;
    while (*s) { fb_char_ex(ui, x, y, *s++, scale, true); x += (int32_t)(6U * scale); }
}

static void fb_text_inv(ndm_ui_engine_t * ui, int32_t x, int32_t y, const char * s, uint8_t scale)
{
    if (NULL == s) return;
    while (*s) { fb_char_ex(ui, x, y, *s++, scale, false); x += (int32_t)(6U * scale); }
}

static void draw_header(ndm_ui_engine_t * ui, const char * title)
{
    fb_fill_rect(ui, 0, 0, 128, 10);
    fb_text_inv(ui, 3, 1, title, 1U);
}

static void draw_badge(ndm_ui_engine_t * ui, int32_t x, int32_t y, const char * label)
{
    if (!label) return;
    int32_t w = (int32_t)(strlen(label) * 6U) + 4;
    fb_fill_rect(ui, x, y, w, 9);
    fb_text_inv(ui, x + 2, y + 1, label, 1U);
}

static void draw_progress(ndm_ui_engine_t * ui, int32_t x, int32_t y, int32_t w, int32_t h, int cur, int max_v)
{
    fb_rect(ui, x, y, w, h);
    if ((max_v <= 0) || (cur <= 0)) return;
    int32_t inner = w - 4;
    int32_t fill = (cur * inner) / max_v;
    if (fill > inner) fill = inner;
    if (fill > 0) fb_fill_rect(ui, x + 2, y + 2, fill, h - 4);
}

static bool ssd1306_cmd(uint8_t cmd)
{
    uint8_t pkt[2] = { 0x00U, cmd };
    return ndm_i2c_write_bytes(NDM_OLED_ADDR_7BIT, pkt, sizeof(pkt));
}

static bool fb_flush(ndm_ui_engine_t * ui)
{
    if (!ui->ready) return false;
    for (uint8_t page = 0U; page < 8U; page++)
    {
        (void)ssd1306_cmd((uint8_t)(0xB0U | page));
        (void)ssd1306_cmd(0x00U);
        (void)ssd1306_cmd(0x10U);
        uint8_t pkt[1U + NDM_OLED_WIDTH];
        pkt[0] = 0x40U;
        memcpy(&pkt[1], &ui->fb[(uint32_t)page * NDM_OLED_WIDTH], NDM_OLED_WIDTH);
        if (!ndm_i2c_write_bytes(NDM_OLED_ADDR_7BIT, pkt, sizeof(pkt))) return false;
    }
    return true;
}

bool ndm_ui_init(ndm_ui_engine_t * ui)
{
    if (NULL == ui) return false;
    memset(ui, 0, sizeof(*ui));
    ui->state = NDM_UI_STATE_PATIENT_ID;
    static const uint8_t cmds[] = {
        0xAEU, 0xD5U, 0x80U, 0xA8U, 0x3FU, 0xD3U, 0x00U, 0x40U,
        0x8DU, 0x14U, 0x20U, 0x00U, 0xA1U, 0xC8U, 0xDAU, 0x12U,
        0x81U, 0xCFU, 0xD9U, 0xF1U, 0xDBU, 0x40U, 0xA4U, 0xA6U, 0xAFU
    };
    for (size_t i = 0; i < sizeof(cmds); i++) if (!ssd1306_cmd(cmds[i])) return false;
    ui->ready = true;
    ndm_ui_render_baby_splash(ui, "2026-12-19", "00:00:00");
    return true;
}

static void draw_baby_frame(ndm_ui_engine_t * ui, const char * date_str, const char * time_str, uint8_t frame)
{
    fb_clear(ui);
    fb_rect(ui, 0, 0, 128, 64);

    /* Pixel-art swaddled baby (left) */
    fb_rect(ui, 9, 9, 22, 20);
    fb_hline(ui, 15, 7, 10);
    fb_pixel(ui, 14, 8, true);
    if ((frame % 4U) == 3U) {
        /* Blink frame */
        fb_hline(ui, 14, 15, 3);
        fb_hline(ui, 24, 15, 3);
    } else {
        fb_fill_rect(ui, 14, 14, 3, 2);
        fb_fill_rect(ui, 24, 14, 3, 2);
    }
    fb_hline(ui, 16, 23, 8);
    fb_pixel(ui, 15, 22, true);
    fb_pixel(ui, 24, 22, true);

    /* Swaddle */
    fb_rect(ui, 7, 30, 26, 25);
    fb_hline(ui, 11, 37, 18);
    fb_hline(ui, 11, 44, 18);
    fb_fill_rect(ui, 17, 33, 6, 2);

    /* Floating heart / pulse */
    int32_t hy = (frame & 1U) ? 8 : 10;
    fb_pixel(ui, 34, hy, true); fb_pixel(ui, 36, hy, true);
    fb_hline(ui, 33, hy + 1, 5);
    fb_hline(ui, 34, hy + 2, 3);
    fb_pixel(ui, 35, hy + 3, true);

    /* Brand + Live Date & Time */
    fb_text(ui, 42, 7,  "NEO DIMETRIX", 1U);
    fb_hline(ui, 42, 16, 80);
    fb_text(ui, 42, 21, "INFANT CARE", 1U);
    fb_text(ui, 42, 34, date_str ? date_str : "----/--/--", 1U);
    fb_text(ui, 42, 46, time_str ? time_str : "--:--:--", 1U);
    (void)fb_flush(ui);
}

void ndm_ui_render_baby_splash(ndm_ui_engine_t * ui, const char * date_str, const char * time_str)
{
    draw_baby_frame(ui, date_str, time_str, 0U);
}

void ndm_ui_render_baby_splash_anim(ndm_ui_engine_t * ui, const char * date_str, const char * time_str)
{
    for (uint8_t f = 0U; f < 6U; f++)
    {
        draw_baby_frame(ui, date_str, time_str, f);
        ndm_delay_us(180000U);
    }
}

void ndm_ui_render_boot_status(ndm_ui_engine_t * ui, uint8_t pct,
                               const char * tof_st, const char * scale_st,
                               const char * rtc_st, const char * wifi_st)
{
    char line[24];
    fb_clear(ui);
    draw_header(ui, "NEO DIMETRIX  RA6E2");
    snprintf(line, sizeof(line), "ToF Laser : %s", tof_st ? tof_st : "...");
    fb_text(ui, 2, 14, line, 1U);
    snprintf(line, sizeof(line), "HX711 Wt  : %s", scale_st ? scale_st : "...");
    fb_text(ui, 2, 24, line, 1U);
    snprintf(line, sizeof(line), "DS3231 RTC: %s", rtc_st ? rtc_st : "...");
    fb_text(ui, 2, 34, line, 1U);
    snprintf(line, sizeof(line), "WiFi Cloud: %s", wifi_st ? wifi_st : "...");
    fb_text(ui, 2, 44, line, 1U);
    draw_progress(ui, 2, 54, 124, 8, (int)pct, 100);
    (void)fb_flush(ui);
}

void ndm_ui_set_state(ndm_ui_engine_t * ui, ndm_ui_state_t state) { if (ui) ui->state = state; }
ndm_ui_state_t ndm_ui_get_state(const ndm_ui_engine_t * ui) { return ui ? ui->state : NDM_UI_STATE_PATIENT_ID; }

void ndm_ui_render_reg_step(ndm_ui_engine_t * ui, const char * header, const char * label,
                            const char * input_buf, const char * footer)
{
    char box[24];
    fb_clear(ui); draw_header(ui, header ? header : "REGISTRATION");
    fb_text(ui, 0, 15, label ? label : "", 1U); fb_rect(ui, 0, 26, 128, 16);
    snprintf(box, sizeof(box), "%s_", (input_buf && input_buf[0]) ? input_buf : "");
    fb_text(ui, 4, 30, box, 1U); fb_hline(ui, 0, 48, 128);
    fb_text(ui, 0, 53, footer ? footer : "[*]Del [#]OK", 1U);
    (void)fb_flush(ui);
}

void ndm_ui_render_id_screen_dt(ndm_ui_engine_t * ui, const char * input_buf,
                                const char * status_msg, const char * dt_short)
{
    char hdr[24];
    if (dt_short && dt_short[0])
    {
        snprintf(hdr, sizeof(hdr), "1.BCN %s", dt_short);
    }
    else
    {
        snprintf(hdr, sizeof(hdr), "1. BIRTH CERT ID");
    }
    ndm_ui_render_reg_step(ui, hdr, "BIRTH CERT ID:", input_buf,
                           (status_msg && status_msg[0]) ? status_msg : "[*]Del [#]Confirm");
}

void ndm_ui_render_id_screen(ndm_ui_engine_t * ui, const char * input_buf, const char * status_msg)
{
    ndm_ui_render_id_screen_dt(ui, input_buf, status_msg, NULL);
}

void ndm_ui_render_tare_prompt(ndm_ui_engine_t * ui, bool is_zeroed)
{
    fb_clear(ui); draw_header(ui, "2. TARE PLATFORM");
    fb_text(ui, 0, 16, "Clear bed/pad", 1U);
    fb_text(ui, 0, 42, is_zeroed ? "Status: ZEROED OK!" : "Press [#] to TARE", 1U);
    fb_hline(ui, 0, 52, 128); fb_text(ui, 0, 55, "[#]Weigh [D]Skip [*]Bk", 1U);
    (void)fb_flush(ui);
}

void ndm_ui_render_weighing(ndm_ui_engine_t * ui, const ndm_weight_reading_t * w)
{
    static const char spin[4] = { '|', '/', '-', '\\' };
    static uint8_t s_idx = 0U;
    char line[24];
    fb_clear(ui); draw_header(ui, "4. WEIGHING  (HX711)");
    float kg_val = w ? w->smoothed_kg : 0.0f;
    if (kg_val < 0.0f) kg_val = 0.0f;
    int32_t mg = (int32_t)(kg_val * 1000.0f + 0.5f);
    snprintf(line, sizeof(line), "%d.%03d kg", (int)(mg / 1000), (int)(mg % 1000));
    fb_text(ui, 6, 15, line, 2U);
    draw_progress(ui, 0, 35, 128, 10, w ? w->stable_progress : 0, 15);
    if (!w || !w->is_present) {
        snprintf(line, sizeof(line), "%c Place Wt / [D]4kg", spin[(s_idx++) & 3U]);
        fb_text(ui, 0, 51, line, 1U);
    } else if (w->is_locked) {
        draw_badge(ui, 0, 50, "LOCKED");
        fb_text(ui, 44, 51, "Press [#] Next", 1U);
    } else {
        int32_t rg = (int32_t)(w->stability_range_grams * 10.0f + 0.5f);
        if (rg < 0) rg = 0;
        snprintf(line, sizeof(line), "%c Jitter:%d.%dg [D]4kg", spin[(s_idx++) & 3U], (int)(rg / 10), (int)(rg % 10));
        fb_text(ui, 0, 51, line, 1U);
    }
    (void)fb_flush(ui);
}

void ndm_ui_render_length(ndm_ui_engine_t * ui, const ndm_length_reading_t * l)
{
    static const char spin[4] = { '|', '/', '-', '\\' };
    static uint8_t s_idx = 0U;
    char line[24];
    fb_clear(ui); draw_header(ui, "3. LENGTH  (VL53L0X)");
    if (l && l->is_valid) {
        float cm_val = (l->smoothed_length_cm < 0.0f) ? 0.0f : l->smoothed_length_cm;
        int32_t mm = (int32_t)(cm_val * 10.0f + 0.5f);
        snprintf(line, sizeof(line), "%d.%d cm", (int)(mm / 10), (int)(mm % 10));
        fb_text(ui, 10, 15, line, 2U);
    } else {
        fb_text(ui, 6, 17, "READING SENSOR...", 1U);
    }
    draw_progress(ui, 0, 35, 128, 10, l ? l->stable_progress : 0, 8);
    if (!l || !l->is_valid) {
        int raw_mm = l ? (int)l->raw_distance_mm : 0;
        snprintf(line, sizeof(line), "%c RAW:%dmm", spin[(s_idx++) & 3U], raw_mm);
        fb_text(ui, 0, 51, line, 1U);
    } else if (l->is_locked) {
        draw_badge(ui, 0, 50, "LOCKED");
        fb_text(ui, 44, 51, "Press [#] Next", 1U);
    } else {
        int32_t rm = (int32_t)(l->stability_range_mm * 10.0f + 0.5f);
        if (rm < 0) rm = 0;
        snprintf(line, sizeof(line), "%c Stabilizing %d.%dmm", spin[(s_idx++) & 3U], (int)(rm / 10), (int)(rm % 10));
        fb_text(ui, 0, 51, line, 1U);
    }
    (void)fb_flush(ui);
}

static void render_summary_frame(ndm_ui_engine_t * ui, const char * name, const char * bcn,
                                 char sex, const char * dob, float weight_kg,
                                 float length_cm, const char * wlz_category, float z_score,
                                 float cursor_z)
{
    char l1[24], l2[24], l3[24], l4[24];
    fb_clear(ui); draw_header(ui, "CLINICAL REPORT");

    /* Row 1: Name (Sex) + DOB */
    char short_name[9] = "Baby";
    if (name && name[0]) { snprintf(short_name, sizeof(short_name), "%s", name); }
    snprintf(l1, sizeof(l1), "%s(%c) %s", short_name, sex, (dob && dob[0]) ? dob : "");
    l1[21] = '\0';
    fb_text(ui, 0, 11, l1, 1U);

    /* Row 2: Birth Cert ID */
    snprintf(l2, sizeof(l2), "BCN:%s", (bcn && bcn[0]) ? bcn : "-");
    l2[21] = '\0';
    fb_text(ui, 0, 20, l2, 1U);

    /* Row 3: Framed 2-column vitals box */
    fb_rect(ui, 0, 28, 63, 10);
    fb_rect(ui, 65, 28, 63, 10);
    int32_t w_c = (int32_t)((weight_kg < 0.0f ? 0.0f : weight_kg) * 100.0f + 0.5f);
    int32_t l_m = (int32_t)((length_cm < 0.0f ? 0.0f : length_cm) * 10.0f + 0.5f);
    snprintf(l3, sizeof(l3), "W:%d.%02dkg", (int)(w_c / 100), (int)(w_c % 100));
    fb_text(ui, 3, 29, l3, 1U);
    snprintf(l3, sizeof(l3), "L:%d.%dcm", (int)(l_m / 10), (int)(l_m % 10));
    fb_text(ui, 68, 29, l3, 1U);

    /* Row 4: Z-Score + Status Badge */
    char sign = (z_score < 0.0f) ? '-' : '+';
    float az = (z_score < 0.0f) ? -z_score : z_score;
    int32_t zx = (int32_t)(az * 100.0f + 0.5f);
    snprintf(l4, sizeof(l4), "Z:%c%d.%02d", sign, (int)(zx / 100), (int)(zx % 100));
    fb_text(ui, 0, 39, l4, 1U);
    draw_badge(ui, 54, 39, wlz_category ? wlz_category : "OK");

    /* Row 5: Clinical Z-Score Zone Graph (-4.0 to +4.0 SD, x=4..123, y=49..55) */
    fb_rect(ui, 4, 50, 120, 6);
    /* Shaded SAM zone (-4..-3: x=4..19) & MAM zone (-3..-2: x=19..34) */
    for (int32_t x = 5; x < 19; x += 2) { fb_pixel(ui, x, 52, true); fb_pixel(ui, x, 53, true); fb_pixel(ui, x, 54, true); }
    for (int32_t x = 20; x < 34; x += 3) { fb_pixel(ui, x, 52, true); fb_pixel(ui, x, 54, true); }
    /* Zone dividers at -3 (19), -2 (34), 0 (64), +2 (94), +3 (109) */
    static const int32_t ticks[5] = { 19, 34, 64, 94, 109 };
    for (int t = 0; t < 5; t++)
    {
        for (int32_t yy = 50; yy < 56; yy++) fb_pixel(ui, ticks[t], yy, true);
    }

    float zc = cursor_z;
    if (zc < -4.0f) zc = -4.0f;
    if (zc >  4.0f) zc =  4.0f;
    int32_t zx_pos = 4 + (int32_t)(((zc + 4.0f) / 8.0f) * 119.0f);
    /* Downward pointer arrow above the bar + solid cursor inside */
    fb_hline(ui, zx_pos - 2, 47, 5);
    fb_hline(ui, zx_pos - 1, 48, 3);
    fb_pixel(ui, zx_pos,     49, true);
    fb_fill_rect(ui, zx_pos - 1, 51, 3, 4);

    /* Row 6: Footer */
    fb_text(ui, 0, 57, "[#]Upload   [*]Redo", 1U);
    (void)fb_flush(ui);
}

void ndm_ui_render_summary_full(ndm_ui_engine_t * ui, const char * name, const char * bcn,
                                char sex, const char * dob, float weight_kg,
                                float length_cm, const char * wlz_category, float z_score)
{
    render_summary_frame(ui, name, bcn, sex, dob, weight_kg, length_cm, wlz_category, z_score, z_score);
}

void ndm_ui_render_summary_anim(ndm_ui_engine_t * ui, const char * name, const char * bcn,
                                char sex, const char * dob, float weight_kg,
                                float length_cm, const char * wlz_category, float z_score)
{
    float target = z_score;
    if (target < -4.0f) target = -4.0f;
    if (target >  4.0f) target =  4.0f;
    for (int step = 1; step <= 4; step++)
    {
        float cz = -4.0f + ((target + 4.0f) * ((float)step / 4.0f));
        render_summary_frame(ui, name, bcn, sex, dob, weight_kg, length_cm, wlz_category, z_score, cz);
        ndm_delay_us(60000U);
    }
}

void ndm_ui_render_summary(ndm_ui_engine_t * ui, const char * patient_id, float weight_kg,
                           float length_cm, const char * wlz_category, float z_score)
{
    ndm_ui_render_summary_full(ui, NULL, patient_id, '-', NULL, weight_kg, length_cm, wlz_category, z_score);
}

void ndm_ui_render_message(ndm_ui_engine_t * ui, const char * title, const char * msg)
{
    fb_clear(ui); draw_header(ui, title ? title : "INFO");
    fb_rect(ui, 2, 16, 124, 34);
    fb_text(ui, 6, 29, msg ? msg : "", 1U);
    (void)fb_flush(ui);
}
