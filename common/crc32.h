#ifndef CRC32_H
#define CRC32_H
#include <stdint.h>

/* CRC-32 as used by zlib, PNG and Ethernet (polynomial 0xEDB88320, reflected).
 * Same call style as Python's zlib.crc32(data, value):
 *   crc = crc32_update(0, part1, n1);
 *   crc = crc32_update(crc, part2, n2);     // same result as one call over part1+part2
 * CRC32 finds accidental damage. It is NOT security: anyone can make a bad file with the same CRC. */
uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len);
#endif
