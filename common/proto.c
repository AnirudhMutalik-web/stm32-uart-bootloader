#include <stddef.h>
#include "proto.h"
#include "crc32.h"

void proto_parser_init(proto_parser_t *p)
{
    p->state = PROTO_RX_WAIT_SOF;
    p->last_ms = 0u;
    p->count = 0u;
    p->type = 0u;
    p->seq = 0u;
    p->len = 0u;
}

static uint32_t frame_crc(uint8_t type, uint8_t seq, uint8_t len, const uint8_t *payload)
{
    uint32_t crc = crc32_update(0u, &type, 1u);
    crc = crc32_update(crc, &seq, 1u);
    crc = crc32_update(crc, &len, 1u);
    if (len > 0u) { crc = crc32_update(crc, payload, len); }
    return crc;
}

proto_event_t proto_parser_feed(proto_parser_t *p, uint8_t b, uint32_t now_ms)
{
    if (p->state != PROTO_RX_WAIT_SOF && (now_ms - p->last_ms) > PROTO_GAP_MS) {
        p->state = PROTO_RX_WAIT_SOF;            /* the frame stalled: forget it, treat this byte as new */
    }
    p->last_ms = now_ms;

    switch (p->state) {
    case PROTO_RX_WAIT_SOF:
        if (b == PROTO_SOF) { p->state = PROTO_RX_HEADER; p->count = 0u; }
        return PROTO_EV_NONE;

    case PROTO_RX_HEADER:
        if (p->count == 0u)      { p->type = b; }
        else if (p->count == 1u) { p->seq = b; }
        else                     { p->len = b; }
        p->count++;
        if (p->count < 3u) { return PROTO_EV_NONE; }
        if (p->len > PROTO_PAYLOAD_MAX) {
            p->state = PROTO_RX_WAIT_SOF;
            return PROTO_EV_BAD_LEN;
        }
        p->count = 0u;
        p->state = (p->len == 0u) ? PROTO_RX_CRC : PROTO_RX_PAYLOAD;
        return PROTO_EV_NONE;

    case PROTO_RX_PAYLOAD:
        p->payload[p->count] = b;
        p->count++;
        if (p->count >= p->len) { p->count = 0u; p->state = PROTO_RX_CRC; }
        return PROTO_EV_NONE;

    case PROTO_RX_CRC: {
        p->crc_bytes[p->count] = b;
        p->count++;
        if (p->count < 4u) { return PROTO_EV_NONE; }
        p->state = PROTO_RX_WAIT_SOF;
        uint32_t got = (uint32_t)p->crc_bytes[0] | ((uint32_t)p->crc_bytes[1] << 8)
                     | ((uint32_t)p->crc_bytes[2] << 16) | ((uint32_t)p->crc_bytes[3] << 24);
        return (got == frame_crc(p->type, p->seq, p->len, p->payload)) ? PROTO_EV_FRAME : PROTO_EV_BAD_CRC;
    }
    default:
        p->state = PROTO_RX_WAIT_SOF;
        return PROTO_EV_NONE;
    }
}

uint32_t proto_build(uint8_t *out, uint8_t type, uint8_t seq, const uint8_t *payload, uint8_t len)
{
    if (len > PROTO_PAYLOAD_MAX || (len > 0u && payload == NULL)) { return 0u; }
    out[0] = PROTO_SOF;
    out[1] = type;
    out[2] = seq;
    out[3] = len;
    for (uint32_t i = 0u; i < len; i++) { out[4u + i] = payload[i]; }
    uint32_t crc = frame_crc(type, seq, len, payload);
    out[4u + len]      = (uint8_t)(crc & 0xFFu);
    out[4u + len + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    out[4u + len + 2u] = (uint8_t)((crc >> 16) & 0xFFu);
    out[4u + len + 3u] = (uint8_t)((crc >> 24) & 0xFFu);
    return 8u + len;
}
