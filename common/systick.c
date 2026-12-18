#include "systick.h"
#include "stm32f103_regs.h"

#define RELOAD_MAX 0x00FFFFFFu

static volatile uint32_t tick_count;

systick_status_t systick_init(uint32_t core_hz, uint32_t tick_hz)
{
    if (tick_hz == 0u || core_hz < tick_hz) return SYSTICK_ERR_PARAM;
    uint32_t reload = core_hz / tick_hz - 1u;
    if (reload > RELOAD_MAX) return SYSTICK_ERR_PARAM;

    tick_count = 0u;
    SysTick->LOAD = reload;
    SysTick->VAL  = 0u;
    SysTick->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE;
    return SYSTICK_OK;
}

void SysTick_Handler(void) { tick_count++; }

uint32_t systick_ticks(void) { return tick_count; }

uint32_t systick_elapsed(uint32_t start) { return tick_count - start; }

void systick_delay(uint32_t ticks)
{
    uint32_t start = tick_count;
    while (systick_elapsed(start) < ticks) { /* wait for ISR to advance the tick */ }
}
