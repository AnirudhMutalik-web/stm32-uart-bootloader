#ifndef PROTO_H
#define PROTO_H
#include <stdint.h>

/* Frame layout. Multi-byte numbers are little-endian.
-   [0]       SOF   0xA5
-   [1]       TYPE
-   [2]       SEQ   the host counts up; the device copies it into its answer
-   [3]       LEN   payload length, 0..PROTO_PAYLOAD_MAX
-   [4..]     payload (LEN bytes)
-   [4+LEN]   CRC32, 4 bytes, over TYPE, SEQ, LEN and the payload (not over SOF)
- The host sends ONE frame, then waits for the answer (stop-and-wait). */
#define PROTO_SOF          0xA5u
#define PROTO_PAYLOAD_MAX  68u     /* room for a 4-byte offset + 64 data bytes */
#define PROTO_FRAME_MAX    76u     /* 1 + 3 + 68 + 4 : always smaller than the 128-byte UART ring */
#define PROTO_GAP_MS       100u    /* a frame that stalls this long is dropped */

/* Frame types: host to device */
#define PROTO_T_PING   0x01u       /* empty payload. Answer: ACK with 2 bytes: protocol version, 0 */
#define PROTO_T_ECHO   0x02u       /* any payload. Answer: ACK with the same payload */
#define PROTO_T_BEGIN  0x10u       /* 8 bytes: fw_size (u32), fw_crc32 (u32). Sets flag, erases app */
#define PROTO_T_DATA   0x11u       /* 4-byte offset (u32) + 2..64 data bytes (even length) */
#define PROTO_T_FINISH 0x12u       /* empty payload. Writes header last, validates, clears flag */
/* Frame types: device to host */
#define PROTO_T_ACK    0x06u
#define PROTO_T_NACK   0x15u       /* payload: 1 reason byte */

#define PROTO_VERSION        1u
#define PROTO_NACK_BAD_CRC   1u
#define PROTO_NACK_BAD_LEN   2u
#define PROTO_NACK_BAD_TYPE  3u
#define PROTO_NACK_BAD_STATE 4u
#define PROTO_NACK_BAD_ARG   5u
#define PROTO_NACK_FLASH     6u
#define PROTO_NACK_BAD_IMAGE 7u

typedef enum {
    PROTO_RX_WAIT_SOF = 0,
    PROTO_RX_HEADER,
    PROTO_RX_PAYLOAD,
    PROTO_RX_CRC
} proto_rx_state_t;

typedef enum {
    PROTO_EV_NONE = 0,   /* need more bytes */
    PROTO_EV_FRAME,      /* a good frame is ready: read type, seq, len, payload now */
    PROTO_EV_BAD_CRC,    /* frame complete but CRC wrong (seq is untrusted) */
    PROTO_EV_BAD_LEN     /* LEN too big; the parser went back to waiting for SOF */
} proto_event_t;

typedef struct {
    proto_rx_state_t state;
    uint32_t last_ms;
    uint32_t count;
    uint8_t  type, seq, len;
    uint8_t  payload[PROTO_PAYLOAD_MAX];
    uint8_t  crc_bytes[4];
} proto_parser_t;

void proto_parser_init(proto_parser_t *p);

/* Feed one received byte. now_ms is a running millisecond clock. */
proto_event_t proto_parser_feed(proto_parser_t *p, uint8_t byte, uint32_t now_ms);

/* Writes a frame into out (needs PROTO_FRAME_MAX bytes). Returns its length, or 0 if len is too big. */
uint32_t proto_build(uint8_t *out, uint8_t type, uint8_t seq, const uint8_t *payload, uint8_t len);
#endif
