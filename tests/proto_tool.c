/* Host tool for testing proto.c.
 *   proto_tool build <type> <seq> <payload-hex>      prints the frame as hex
 *   proto_tool parse <hex> [gap_before_index]        feeds bytes to the parser, prints events.
 *     gap_before_index: wait 150 ms before that byte (simulates a stalled frame). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "proto.h"

static size_t hex2bin(const char *h, uint8_t *out, size_t max)
{
    size_t n = 0;
    while (h[0] != '\0' && h[1] != '\0' && n < max) {
        char t[3] = { h[0], h[1], 0 };
        out[n++] = (uint8_t)strtoul(t, NULL, 16);
        h += 2;
    }
    return n;
}

int main(int argc, char **argv)
{
    static uint8_t buf[4096];
    if (argc >= 5 && strcmp(argv[1], "build") == 0) {
        uint8_t pl[300];
        size_t n = hex2bin(argv[4], pl, sizeof pl);
        uint8_t out[PROTO_FRAME_MAX];
        uint32_t len = proto_build(out, (uint8_t)strtoul(argv[2], NULL, 0), (uint8_t)strtoul(argv[3], NULL, 0), pl, (uint8_t)n);
        if (len == 0u) { puts("TOO_LONG"); return 0; }
        for (uint32_t i = 0; i < len; i++) { printf("%02x", out[i]); }
        printf("\n");
        return 0;
    }
    if (argc >= 3 && strcmp(argv[1], "parse") == 0) {
        size_t n = hex2bin(argv[2], buf, sizeof buf);
        long gap = (argc >= 4) ? strtol(argv[3], NULL, 10) : -1;
        proto_parser_t p;
        proto_parser_init(&p);
        uint32_t now = 0;
        for (size_t i = 0; i < n; i++) {
            now += ((long)i == gap) ? 150u : 1u;
            proto_event_t ev = proto_parser_feed(&p, buf[i], now);
            if (ev == PROTO_EV_FRAME) {
                printf("FRAME %u %u ", p.type, p.seq);
                for (uint32_t k = 0; k < p.len; k++) { printf("%02x", p.payload[k]); }
                printf("\n");
            } else if (ev == PROTO_EV_BAD_CRC) { printf("BAD_CRC %u\n", p.seq); }
            else if (ev == PROTO_EV_BAD_LEN)   { printf("BAD_LEN %u\n", p.seq); }
        }
        return 0;
    }
    fprintf(stderr, "usage: see source\n");
    return 2;
}
