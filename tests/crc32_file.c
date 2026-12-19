/* Host tool: prints the CRC32 of a file. Optional second argument = split point,
 * to prove that chaining two calls gives the same answer as one call. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "crc32.h"

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s file [split]\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) { perror("open"); return 2; }
    static uint8_t buf[1u << 20];
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);

    uint32_t crc;
    if (argc >= 3) {
        size_t split = (size_t)strtoul(argv[2], NULL, 10);
        if (split > n) { split = n; }
        crc = crc32_update(0u, buf, (uint32_t)split);
        crc = crc32_update(crc, buf + split, (uint32_t)(n - split));
    } else {
        crc = crc32_update(0u, buf, (uint32_t)n);
    }
    printf("%08x\n", (unsigned)crc);
    return 0;
}
