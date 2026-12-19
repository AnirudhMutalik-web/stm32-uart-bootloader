/* Milestone 4 device test: answers PING and ECHO frames on USART1 (PA9 = TX, PA10 = RX) at 115200.
 * The onboard LED (PC13) toggles for every good frame. Damaged frames get a NACK. */
#include <stdint.h>
#include "rcc.h"
#include "systick.h"
#include "gpio.h"
#include "uart.h"
#include "proto.h"

static void send(uint8_t type, uint8_t seq, const uint8_t *payload, uint8_t len)
{
    uint8_t out[PROTO_FRAME_MAX];
    uint32_t n = proto_build(out, type, seq, payload, len);
    if (n > 0u) { (void)uart_write(UART_1, out, n); }
}

static void send_nack(uint8_t seq, uint8_t reason)
{
    send(PROTO_T_NACK, seq, &reason, 1u);
}

int main(void)
{
    uint32_t hz = (rcc_init_72mhz() == RCC_OK) ? SYSCLK_HZ : 8000000u;
    (void)systick_init(hz, 1000u);
    (void)uart_init(UART_1, 115200u, hz);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);

    proto_parser_t parser;
    proto_parser_init(&parser);

    for (;;) {
        uint8_t b;
        while (uart_read_byte(UART_1, &b) == UART_OK) {
            proto_event_t ev = proto_parser_feed(&parser, b, systick_ticks());
            if (ev == PROTO_EV_FRAME) {
                (void)gpio_toggle(GPIO_PORT_C, 13);
                if (parser.type == PROTO_T_PING) {
                    const uint8_t info[2] = { PROTO_VERSION, 0u };
                    send(PROTO_T_ACK, parser.seq, info, 2u);
                } else if (parser.type == PROTO_T_ECHO) {
                    send(PROTO_T_ACK, parser.seq, parser.payload, parser.len);
                } else {
                    send_nack(parser.seq, PROTO_NACK_BAD_TYPE);
                }
            } else if (ev == PROTO_EV_BAD_CRC) {
                send_nack(0u, PROTO_NACK_BAD_CRC);        /* the damaged frame's seq cannot be trusted */
            } else if (ev == PROTO_EV_BAD_LEN) {
                send_nack(0u, PROTO_NACK_BAD_LEN);
            }
        }
    }
}
