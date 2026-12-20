#ifndef IMAGE_H
#define IMAGE_H
#include <stdint.h>

/* App image layout in flash (single slot, no rollback):
 *   0x08004000  header area, 512 bytes. The first 16 bytes are the header, the rest stays 0xFF.
 *   0x08004200  firmware. Its vector table must sit here: the chip needs it on a 512-byte boundary.
 * Header (16 bytes, little-endian):
 *   [0]  magic     0x31495746  (the bytes "FWI1")
 *   [4]  size      firmware length in bytes: multiple of 4, IMAGE_SIZE_MIN..IMAGE_SIZE_MAX
 *   [8]  crc32     CRC32 of the firmware bytes (same as Python zlib.crc32)
 *   [12] reserved  must be 0
 * CRC32 finds accidental damage. It is NOT security: anyone can make a bad image with a matching CRC. */
#define IMAGE_HEADER_ADDR  0x08004000u
#define IMAGE_HEADER_AREA  0x200u
#define IMAGE_FW_ADDR      0x08004200u
#define IMAGE_SIZE_MIN     64u
#define IMAGE_SIZE_MAX     47616u        /* up to the update flag page at 0x0800FC00 */
#define IMAGE_MAGIC        0x31495746u
#define IMAGE_RAM_BASE     0x20000000u
#define IMAGE_RAM_END      0x20005000u   /* 20 KB of RAM */

typedef enum {
    IMAGE_OK = 0,
    IMAGE_ERR_EMPTY,      /* header area is erased: nothing was flashed */
    IMAGE_ERR_MAGIC,
    IMAGE_ERR_SIZE,
    IMAGE_ERR_RESERVED,
    IMAGE_ERR_CRC,
    IMAGE_ERR_STACK,      /* first vector word is not a sensible stack pointer */
    IMAGE_ERR_RESET       /* second vector word is not inside the firmware */
} image_status_t;

/* hdr points at the header; the firmware follows IMAGE_HEADER_AREA bytes later.
 * hdr_addr is the flash address those bytes live at (IMAGE_HEADER_ADDR on the chip). */
image_status_t image_check(const uint8_t *hdr, uint32_t hdr_addr);

const char *image_status_text(image_status_t s);
#endif
