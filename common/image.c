#include "image.h"
#include "crc32.h"

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

image_status_t image_check(const uint8_t *hdr, uint32_t hdr_addr)
{
    uint32_t magic = rd32(hdr);
    uint32_t size  = rd32(hdr + 4);
    uint32_t crc   = rd32(hdr + 8);
    uint32_t rsv   = rd32(hdr + 12);

    if (magic == 0xFFFFFFFFu) { return IMAGE_ERR_EMPTY; }
    if (magic != IMAGE_MAGIC) { return IMAGE_ERR_MAGIC; }
    if (size < IMAGE_SIZE_MIN || size > IMAGE_SIZE_MAX || (size % 4u) != 0u) { return IMAGE_ERR_SIZE; }
    if (rsv != 0u) { return IMAGE_ERR_RESERVED; }

    const uint8_t *fw = hdr + IMAGE_HEADER_AREA;
    uint32_t fw_addr = hdr_addr + IMAGE_HEADER_AREA;

    if (crc32_update(0u, fw, size) != crc) { return IMAGE_ERR_CRC; }

    uint32_t sp = rd32(fw);
    uint32_t reset = rd32(fw + 4);
    if (sp <= IMAGE_RAM_BASE || sp > IMAGE_RAM_END || (sp % 4u) != 0u) { return IMAGE_ERR_STACK; }
    if ((reset & 1u) == 0u) { return IMAGE_ERR_RESET; }              /* Thumb code: bit 0 must be set */
    uint32_t target = reset & ~1u;
    if (target < fw_addr || target >= (fw_addr + size)) { return IMAGE_ERR_RESET; }
    return IMAGE_OK;
}

const char *image_status_text(image_status_t s)
{
    switch (s) {
    case IMAGE_OK:           return "image ok";
    case IMAGE_ERR_EMPTY:    return "no image (header area is erased)";
    case IMAGE_ERR_MAGIC:    return "bad magic number";
    case IMAGE_ERR_SIZE:     return "bad size";
    case IMAGE_ERR_RESERVED: return "reserved word is not zero";
    case IMAGE_ERR_CRC:      return "CRC does not match";
    case IMAGE_ERR_STACK:    return "bad stack pointer";
    case IMAGE_ERR_RESET:    return "bad reset address";
    default:                 return "unknown error";
    }
}
