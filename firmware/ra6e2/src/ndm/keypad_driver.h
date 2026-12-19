#ifndef KEYPAD_DRIVER_H
#define KEYPAD_DRIVER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NDM_KEYPAD_ROWS    4U
#define NDM_KEYPAD_COLS    4U
#define NDM_KEYPAD_BUF_MAX 12U
#define NDM_KEYPAD_NONE    '\0'

typedef enum
{
    NDM_KEY_EVENT_NONE = 0,
    NDM_KEY_EVENT_TYPING,
    NDM_KEY_EVENT_BACKSPACE,
    NDM_KEY_EVENT_SUBMIT,
    NDM_KEY_EVENT_ACTION
} ndm_key_event_t;

typedef struct
{
    char            pressed_key;
    ndm_key_event_t event;
    char            buffer[NDM_KEYPAD_BUF_MAX + 1U];
    bool            is_submitted;
} ndm_keypad_result_t;

typedef struct
{
    char     buffer[NDM_KEYPAD_BUF_MAX + 1U];
    size_t   len;
    char     last_key;
    uint32_t last_scan_ms;
    bool     initialized;
} ndm_keypad_driver_t;

void ndm_keypad_init(ndm_keypad_driver_t * drv);
void ndm_keypad_clear_buffer(ndm_keypad_driver_t * drv);
const char * ndm_keypad_get_buffer(const ndm_keypad_driver_t * drv);
bool ndm_keypad_set_buffer(ndm_keypad_driver_t * drv, const char * text);
ndm_keypad_result_t ndm_keypad_update(ndm_keypad_driver_t * drv, uint32_t now_ms);

#endif
