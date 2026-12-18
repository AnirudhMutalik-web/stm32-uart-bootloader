#ifndef SYSTICK_H
#define SYSTICK_H
#include <stdint.h>

typedef enum { SYSTICK_OK = 0, SYSTICK_ERR_PARAM } systick_status_t;

/* Starts a periodic tick at tick_hz from a core clock of core_hz (24-bit reload limit applies). */
systick_status_t systick_init(uint32_t core_hz, uint32_t tick_hz);
uint32_t systick_ticks(void);
/* Wrap-safe: ticks elapsed since 'start' (a value previously from systick_ticks()). */
uint32_t systick_elapsed(uint32_t start);
void systick_delay(uint32_t ticks);
void SysTick_Handler(void);
#endif
