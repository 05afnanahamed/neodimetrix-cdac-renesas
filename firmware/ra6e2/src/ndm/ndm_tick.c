#include "hal_data.h"
#include <stdint.h>

static volatile uint32_t g_ndm_ms = 0U;

void ndm_tick_init(void)
{
    uint32_t ticks = SystemCoreClock / 1000U;
    if (ticks > 0U)
    {
        (void)SysTick_Config(ticks);
    }
}

void ndm_tick_1ms(void)
{
    g_ndm_ms++;
}

uint32_t ndm_tick_get_ms(void)
{
    return g_ndm_ms;
}

void SysTick_Handler(void)
{
    g_ndm_ms++;
}
