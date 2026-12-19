#ifndef FLASH_H
#define FLASH_H
#include <stdint.h>

#define FLASH_PAGE_SIZE   1024u
#define FLASH_ALLOW_START 0x08004000u   /* below this is the bootloader: never touched */
#define FLASH_ALLOW_END   0x08010000u   /* 64 KB limit, so it works on every Blue Pill */

typedef enum {
    FLASH_OK = 0,
    FLASH_ERR_RANGE,      /* address or length outside the allowed area */
    FLASH_ERR_ALIGN,      /* page not 1 KB aligned, or address/length not even */
    FLASH_ERR_TIMEOUT,    /* flash stayed busy too long */
    FLASH_ERR_HW,         /* chip reported a program or write-protect error */
    FLASH_ERR_VERIFY      /* read-back did not match what we wrote */
} flash_status_t;

/* Unlocks, erases one 1 KB page, checks it reads back as 0xFF, locks again. */
flash_status_t flash_erase_page(uint32_t addr);

/* Writes len bytes (addr and len must be even). The area must be erased first.
 * Every 16-bit word is read back and checked right after it is written. */
flash_status_t flash_program(uint32_t addr, const uint8_t *data, uint32_t len);

/* Copies len bytes out of flash. Any flash address is allowed for reading. */
void flash_read(uint32_t addr, uint8_t *out, uint32_t len);
#endif
