/* Interrupted-update flag stored in the 1 KB flash page at 0x0800FC00. */
#include "flag.h"
#include "flash.h"

int flag_is_set(void)
{
    const volatile uint32_t *p = (const volatile uint32_t *)UPDATE_FLAG_ADDR;
    return (*p != 0xFFFFFFFFu) ? 1 : 0;
}

int flag_set(void)
{
    uint8_t magic[4] = {
        (uint8_t)(UPDATE_FLAG_MAGIC & 0xFFu),
        (uint8_t)((UPDATE_FLAG_MAGIC >> 8) & 0xFFu),
        (uint8_t)((UPDATE_FLAG_MAGIC >> 16) & 0xFFu),
        (uint8_t)((UPDATE_FLAG_MAGIC >> 24) & 0xFFu)
    };

    if (flag_is_set()) {
        if (flash_erase_page(UPDATE_FLAG_ADDR) != FLASH_OK) { return -1; }
    }
    return (flash_program(UPDATE_FLAG_ADDR, magic, 4u) == FLASH_OK) ? 0 : -1;
}

int flag_clear(void)
{
    return (flash_erase_page(UPDATE_FLAG_ADDR) == FLASH_OK) ? 0 : -1;
}
