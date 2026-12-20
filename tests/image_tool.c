/* Host tool: runs image_check on an image file as if it were in flash at 0x08004000.
 * Flash that was never written reads as 0xFF, so the buffer starts out all 0xFF.
 * Prints:  <code> <text>   (code 0 = image ok) */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "image.h"

int main(int argc, char **argv)
{
    static uint8_t flash[IMAGE_HEADER_AREA + IMAGE_SIZE_MAX];
    if (argc != 2) { fprintf(stderr, "usage: %s image.bin\n", argv[0]); return 2; }
    memset(flash, 0xFF, sizeof flash);
    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) { perror("open"); return 2; }
    (void)fread(flash, 1, sizeof flash, f);
    fclose(f);
    image_status_t s = image_check(flash, IMAGE_HEADER_ADDR);
    printf("%d %s\n", (int)s, image_status_text(s));
    return (s == IMAGE_OK) ? 0 : 1;
}
