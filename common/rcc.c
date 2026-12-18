#include "rcc.h"
#include "stm32f103_regs.h"

#define WAIT_LIMIT 100000u

static int wait_set(const volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0; i < WAIT_LIMIT; i++)
        if ((*reg & mask) == mask) return 1;
    return 0;
}

rcc_status_t rcc_init_72mhz(void)
{
    RCC->CR |= RCC_CR_HSEON;
    if (!wait_set(&RCC->CR, RCC_CR_HSERDY)) return RCC_ERR_HSE_TIMEOUT;

    /* Flash needs 2 wait states above 48 MHz; must be set BEFORE speeding up. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY_MASK) | FLASH_ACR_LATENCY_2 | FLASH_ACR_PRFTBE;

    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_PLLMUL_MASK | RCC_CFGR_PPRE1_MASK))
              | RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL9 | RCC_CFGR_PPRE1_DIV2;

    RCC->CR |= RCC_CR_PLLON;
    if (!wait_set(&RCC->CR, RCC_CR_PLLRDY)) return RCC_ERR_PLL_TIMEOUT;

    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_PLL;
    if (!wait_set(&RCC->CFGR, RCC_CFGR_SWS_PLL)) return RCC_ERR_SWITCH_TIMEOUT;
    return RCC_OK;
}
