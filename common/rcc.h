#ifndef RCC_H
#define RCC_H
#include <stdint.h>

#define SYSCLK_HZ 72000000u

typedef enum { RCC_OK = 0, RCC_ERR_HSE_TIMEOUT, RCC_ERR_PLL_TIMEOUT, RCC_ERR_SWITCH_TIMEOUT } rcc_status_t;

/* HSE (8 MHz crystal) -> PLL x9 = 72 MHz SYSCLK, APB1 = 36 MHz, APB2 = 72 MHz, flash 2 wait states.
 * Every wait is bounded; on failure the system stays on the internal HSI clock. */
rcc_status_t rcc_init_72mhz(void);
#endif
