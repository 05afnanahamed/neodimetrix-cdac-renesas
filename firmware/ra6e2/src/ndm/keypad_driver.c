#include "keypad_driver.h"
#include <stddef.h>
#include <string.h>

static const char s_key_map[NDM_KEYPAD_ROWS][NDM_KEYPAD_COLS] = {
    { '1', '2', '3', 'A' },
    { '4', '5', '6', 'B' },
    { '7', '8', '9', 'C' },
    { '*', '0', '#', 'D' }
};

__attribute__((weak)) void ndm_keypad_write_row(uint8_t row, bool high) { (void)row; (void)high; }
__attribute__((weak)) bool ndm_keypad_read_col_active(uint8_t col) { (void)col; return false; }

static char scan_matrix(void)
{
    for (uint8_t r = 0U; r < NDM_KEYPAD_ROWS; r++)
    {
        for (uint8_t i = 0U; i < NDM_KEYPAD_ROWS; i++) ndm_keypad_write_row(i, true);
        ndm_keypad_write_row(r, false);
        for (uint8_t c = 0U; c < NDM_KEYPAD_COLS; c++)
        {
            if (ndm_keypad_read_col_active(c))
            {
                ndm_keypad_write_row(r, true);
                return s_key_map[r][c];
            }
        }
    }
    for (uint8_t i = 0U; i < NDM_KEYPAD_ROWS; i++) ndm_keypad_write_row(i, true);
    return NDM_KEYPAD_NONE;
}

void ndm_keypad_init(ndm_keypad_driver_t * drv) { if (drv) { memset(drv, 0, sizeof(*drv)); drv->initialized = true; } }
void ndm_keypad_clear_buffer(ndm_keypad_driver_t * drv) { if (drv) { memset(drv->buffer, 0, sizeof(drv->buffer)); drv->len = 0U; } }
const char * ndm_keypad_get_buffer(const ndm_keypad_driver_t * drv) { return drv ? drv->buffer : ""; }

bool ndm_keypad_set_buffer(ndm_keypad_driver_t * drv, const char * text)
{
    if (!drv || !text) return false;
    size_t n = strlen(text);
    if (n > NDM_KEYPAD_BUF_MAX) return false;
    memcpy(drv->buffer, text, n + 1U);
    drv->len = n;
    return true;
}

ndm_keypad_result_t ndm_keypad_update(ndm_keypad_driver_t * drv, uint32_t now_ms)
{
    ndm_keypad_result_t res = { NDM_KEYPAD_NONE, NDM_KEY_EVENT_NONE, { 0 }, false };
    if (!drv) return res;
    memcpy(res.buffer, drv->buffer, sizeof(res.buffer));
    if ((now_ms - drv->last_scan_ms) < 25U) return res;

    char key = scan_matrix();
    if (NDM_KEYPAD_NONE == key) { drv->last_key = NDM_KEYPAD_NONE; return res; }
    if (key == drv->last_key) return res;

    drv->last_key = key;
    drv->last_scan_ms = now_ms;
    res.pressed_key = key;

    if ('*' == key)
    {
        if (drv->len > 0U) { drv->len--; drv->buffer[drv->len] = '\0'; }
        res.event = NDM_KEY_EVENT_BACKSPACE;
    }
    else if ('#' == key)
    {
        res.event = NDM_KEY_EVENT_SUBMIT;
        res.is_submitted = (drv->len > 0U);
    }
    else if (('A' == key) || ('B' == key) || ('C' == key) || ('D' == key))
    {
        res.event = NDM_KEY_EVENT_ACTION;
    }
    else if (drv->len < NDM_KEYPAD_BUF_MAX)
    {
        drv->buffer[drv->len++] = key;
        drv->buffer[drv->len] = '\0';
        res.event = NDM_KEY_EVENT_TYPING;
    }

    memcpy(res.buffer, drv->buffer, sizeof(res.buffer));
    return res;
}
