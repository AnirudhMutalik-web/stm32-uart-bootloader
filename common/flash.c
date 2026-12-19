/* Flash driver for STM32F103 (RM0008 ch. 3). Only touches 0x08004000..0x0800FFFF. */
#include <stddef.h>
#include "flash.h"
#include "stm32f103_regs.h"

#define BUSY_LIMIT 2000000u      /* max polls while waiting for BSY to clear (bounded, never hangs) */

static flash_status_t wait_ready(void)
{
    uint32_t n = BUSY_LIMIT;
    while ((FLASH->SR & FLASH_SR_BSY) != 0u) {
        if (--n == 0u) { return FLASH_ERR_TIMEOUT; }
    }
    return FLASH_OK;
}

static void unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0u) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
}

static void lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

static void clear_flags(void)
{
    FLASH->SR = FLASH_SR_EOP | FLASH_SR_PGERR | FLASH_SR_WRPRTERR;   /* write 1 to clear */
}

static flash_status_t check_errors(void)
{
    return ((FLASH->SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) != 0u) ? FLASH_ERR_HW : FLASH_OK;
}

flash_status_t flash_erase_page(uint32_t addr)
{
    if (addr < FLASH_ALLOW_START || addr >= FLASH_ALLOW_END) { return FLASH_ERR_RANGE; }
    if ((addr % FLASH_PAGE_SIZE) != 0u) { return FLASH_ERR_ALIGN; }

    unlock();
    flash_status_t st = wait_ready();
    if (st == FLASH_OK) {
        clear_flags();
        FLASH->CR |= FLASH_CR_PER;
        FLASH->AR = addr;
        FLASH->CR |= FLASH_CR_STRT;
        st = wait_ready();
        FLASH->CR &= ~FLASH_CR_PER;
        if (st == FLASH_OK) { st = check_errors(); }
    }
    lock();

    if (st == FLASH_OK) {                       /* the page must now read as all 1s */
        const volatile uint32_t *p = (const volatile uint32_t *)addr;
        for (uint32_t i = 0u; i < (FLASH_PAGE_SIZE / 4u); i++) {
            if (p[i] != 0xFFFFFFFFu) { return FLASH_ERR_VERIFY; }
        }
    }
    return st;
}

flash_status_t flash_program(uint32_t addr, const uint8_t *data, uint32_t len)
{
    if (data == NULL) { return FLASH_ERR_RANGE; }
    if (((addr | len) & 1u) != 0u) { return FLASH_ERR_ALIGN; }
    if (addr < FLASH_ALLOW_START || addr >= FLASH_ALLOW_END || len > (FLASH_ALLOW_END - addr)) {
        return FLASH_ERR_RANGE;
    }

    unlock();
    flash_status_t st = wait_ready();
    if (st == FLASH_OK) { clear_flags(); }

    for (uint32_t i = 0u; st == FLASH_OK && i < len; i += 2u) {
        uint16_t hw = (uint16_t)((uint32_t)data[i] | ((uint32_t)data[i + 1u] << 8));
        volatile uint16_t *target = (volatile uint16_t *)(addr + i);

        FLASH->CR |= FLASH_CR_PG;
        *target = hw;
        st = wait_ready();
        FLASH->CR &= ~FLASH_CR_PG;
        if (st == FLASH_OK) { st = check_errors(); }
        if (st == FLASH_OK && *target != hw) { st = FLASH_ERR_VERIFY; }
    }
    lock();
    return st;
}

void flash_read(uint32_t addr, uint8_t *out, uint32_t len)
{
    const volatile uint8_t *p = (const volatile uint8_t *)addr;
    for (uint32_t i = 0u; i < len; i++) { out[i] = p[i]; }
}
