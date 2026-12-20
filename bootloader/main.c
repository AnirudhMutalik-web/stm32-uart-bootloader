/* Milestone 6 bootloader: image check, interrupted-update recovery, and UART upload.
- Runs on the chip's own 8 MHz clock (no PLL). USART1 (PA9/PA10) at 115200 baud. */
#include <stddef.h>
#include <stdint.h>
#include "gpio.h"
#include "systick.h"
#include "uart.h"
#include "image.h"
#include "flash.h"
#include "flag.h"
#include "proto.h"
#include "stm32f103_regs.h"

#define CPU_HZ          8000000u
#define BOOT_WAIT_MS    2000u
#define BLINK_MS        150u
#define SCB_VTOR        (*(volatile uint32_t *)0xE000ED08u)
#define SCB_ICSR        (*(volatile uint32_t *)0xE000ED04u)
#define ICSR_PENDSTCLR  (1u << 25)
#define NVIC_ICER(n)    (*(volatile uint32_t *)(0xE000E180u + 4u * (n)))
#define NVIC_ICPR(n)    (*(volatile uint32_t *)(0xE000E280u + 4u * (n)))
#define USART_SR_TC_BIT (1u << 6)
#define RST_USED        ((1u << 2) | (1u << 4) | (1u << 14))   /* GPIOA, GPIOC, USART1 */

typedef struct {
    uint8_t  active;
    uint32_t size;
    uint32_t crc;
    uint32_t next;
} upload_state_t;

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void wr_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_str(const char *s)
{
    uint32_t n = 0u;
    while (s[n] != '\0') { n++; }
    (void)uart_write(UART_1, (const uint8_t *)s, n);
}

static void put_dec(uint32_t v)
{
    char s[11];
    uint32_t i = 10u;
    s[10] = '\0';
    do { i--; s[i] = (char)('0' + (v % 10u)); v /= 10u; } while (v != 0u);
    put_str(&s[i]);
}

static void put_hex(uint32_t v)
{
    char s[11] = "0x00000000";
    for (uint32_t i = 0u; i < 8u; i++) {
        uint32_t d = (v >> (28u - 4u * i)) & 0xFu;
        s[2u + i] = (char)((d < 10u) ? ('0' + d) : ('A' + (d - 10u)));
    }
    put_str(s);
}

static void send_frame(uint8_t type, uint8_t seq, const uint8_t *payload, uint8_t len)
{
    uint8_t out[PROTO_FRAME_MAX];
    uint32_t n = proto_build(out, type, seq, payload, len);
    if (n > 0u) { (void)uart_write(UART_1, out, n); }
}

static void send_nack(uint8_t seq, uint8_t reason)
{
    send_frame(PROTO_T_NACK, seq, &reason, 1u);
}

static void blink(uint32_t times, uint32_t ms)
{
    for (uint32_t i = 0u; i < times; i++) {
        (void)gpio_write(GPIO_PORT_C, 13, 0u);       /* LED on (active low) */
        systick_delay(ms);
        (void)gpio_write(GPIO_PORT_C, 13, 1u);       /* LED off */
        systick_delay(ms);
    }
}

/* Leaves the chip as close to "just reset" as we can, then starts the app. Never returns. */
static void __attribute__((noreturn)) hand_over(uint32_t fw_addr)
{
    uint32_t sp    = *(volatile uint32_t *)fw_addr;
    uint32_t reset = *(volatile uint32_t *)(fw_addr + 4u);

    for (uint32_t i = 0u; i < 100000u; i++) {        /* let the last byte leave the wire */
        if ((USART1->SR & USART_SR_TC_BIT) != 0u) { break; }
    }
    __asm volatile ("cpsid i" ::: "memory");
    SysTick->CTRL = 0u;
    SysTick->VAL = 0u;
    SCB_ICSR = ICSR_PENDSTCLR;
    for (uint32_t n = 0u; n < 8u; n++) {
        NVIC_ICER(n) = 0xFFFFFFFFu;
        NVIC_ICPR(n) = 0xFFFFFFFFu;
    }
    RCC->APB2RSTR |= RST_USED;
    RCC->APB2RSTR &= ~RST_USED;
    SCB_VTOR = fw_addr;
    __asm volatile ("dsb\n isb" ::: "memory");
    __asm volatile ("cpsie i\n msr msp, %0\n bx %1" : : "r"(sp), "r"(reset) : "memory");
    for (;;) { }
}

/* Handles one valid frame. Returns 1 when FINISH succeeded and we should boot the new app. */
static int handle_frame(const proto_parser_t *p, upload_state_t *up)
{
    if (p->type == PROTO_T_PING) {
        const uint8_t info[2] = { PROTO_VERSION, 0u };
        send_frame(PROTO_T_ACK, p->seq, info, 2u);
        return 0;
    }
    if (p->type == PROTO_T_ECHO) {
        send_frame(PROTO_T_ACK, p->seq, p->payload, p->len);
        return 0;
    }
    if (p->type == PROTO_T_BEGIN) {
        if (p->len != 8u) { send_nack(p->seq, PROTO_NACK_BAD_LEN); return 0; }
        uint32_t fw_size = rd_u32(&p->payload[0]);
        uint32_t fw_crc  = rd_u32(&p->payload[4]);
        if (fw_size < IMAGE_SIZE_MIN || fw_size > IMAGE_SIZE_MAX || (fw_size & 3u) != 0u) {
            send_nack(p->seq, PROTO_NACK_BAD_ARG);
            return 0;
        }
        up->active = 0u;
        if (flag_set() != 0) { send_nack(p->seq, PROTO_NACK_FLASH); return 0; }
        uint32_t end_addr = IMAGE_FW_ADDR + fw_size;
        for (uint32_t a = IMAGE_HEADER_ADDR; a < end_addr; a += FLASH_PAGE_SIZE) {
            if (flash_erase_page(a) != FLASH_OK) {
                send_nack(p->seq, PROTO_NACK_FLASH);
                return 0;
            }
        }
        up->active = 1u;
        up->size   = fw_size;
        up->crc    = fw_crc;
        up->next   = 0u;
        send_frame(PROTO_T_ACK, p->seq, NULL, 0u);
        return 0;
    }
    if (p->type == PROTO_T_DATA) {
        if (up->active == 0u) { send_nack(p->seq, PROTO_NACK_BAD_STATE); return 0; }
        if (p->len < 6u || (((uint32_t)p->len - 4u) & 1u) != 0u) {
            send_nack(p->seq, PROTO_NACK_BAD_LEN);
            return 0;
        }
        uint32_t off  = rd_u32(&p->payload[0]);
        uint32_t dlen = (uint32_t)p->len - 4u;
        if ((off & 1u) != 0u || off > up->size || dlen > (up->size - off)) {
            send_nack(p->seq, PROTO_NACK_BAD_ARG);
            return 0;
        }
        if (off == up->next) {
            if (flash_program(IMAGE_FW_ADDR + off, &p->payload[4], dlen) != FLASH_OK) {
                send_nack(p->seq, PROTO_NACK_FLASH);
                return 0;
            }
            up->next += dlen;
            send_frame(PROTO_T_ACK, p->seq, NULL, 0u);
            return 0;
        }
        if ((off + dlen) <= up->next) {
            const volatile uint8_t *fl = (const volatile uint8_t *)(IMAGE_FW_ADDR + off);
            for (uint32_t i = 0u; i < dlen; i++) {
                if (fl[i] != p->payload[4u + i]) {
                    send_nack(p->seq, PROTO_NACK_BAD_ARG);
                    return 0;
                }
            }
            send_frame(PROTO_T_ACK, p->seq, NULL, 0u);
            return 0;
        }
        send_nack(p->seq, PROTO_NACK_BAD_ARG);
        return 0;
    }
    if (p->type == PROTO_T_FINISH) {
        if (up->active == 0u) { send_nack(p->seq, PROTO_NACK_BAD_STATE); return 0; }
        if (p->len != 0u)     { send_nack(p->seq, PROTO_NACK_BAD_LEN);   return 0; }
        if (up->next != up->size) { send_nack(p->seq, PROTO_NACK_BAD_ARG); return 0; }

        uint8_t hdr[16];
        wr_u32(&hdr[0],  IMAGE_MAGIC);
        wr_u32(&hdr[4],  up->size);
        wr_u32(&hdr[8],  up->crc);
        wr_u32(&hdr[12], 0u);
        up->active = 0u;

        if (flash_program(IMAGE_HEADER_ADDR, hdr, 16u) != FLASH_OK) {
            send_nack(p->seq, PROTO_NACK_FLASH);
            return 0;
        }
        if (image_check((const uint8_t *)IMAGE_HEADER_ADDR, IMAGE_HEADER_ADDR) != IMAGE_OK) {
            send_nack(p->seq, PROTO_NACK_BAD_IMAGE);
            return 0;
        }
        if (flag_clear() != 0) {
            send_nack(p->seq, PROTO_NACK_FLASH);
            return 0;
        }
        send_frame(PROTO_T_ACK, p->seq, NULL, 0u);
        return 1;
    }
    send_nack(p->seq, PROTO_NACK_BAD_TYPE);
    return 0;
}

int main(void)
{
    (void)systick_init(CPU_HZ, 1000u);
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);
    (void)gpio_write(GPIO_PORT_C, 13, 1u);
    (void)uart_init(UART_1, 115200u, CPU_HZ);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);

    put_str("\r\nFWI1 bootloader (milestone 6)\r\n");

    int stay_in_boot = 0;
    if (flag_is_set()) {
        put_str("recovery: update flag set\r\n");
        stay_in_boot = 1;
    } else {
        image_status_t st = image_check((const uint8_t *)IMAGE_HEADER_ADDR, IMAGE_HEADER_ADDR);
        if (st != IMAGE_OK) {
            put_str("recovery: "); put_str(image_status_text(st)); put_str("\r\n");
            stay_in_boot = 1;
        } else {
            const volatile uint32_t *h = (const volatile uint32_t *)IMAGE_HEADER_ADDR;
            put_str("image ok: "); put_dec(h[1]);
            put_str(" bytes, crc32 "); put_hex(h[2]);
            put_str("\r\nwait 2s for host...\r\n");
        }
    }

    proto_parser_t parser;
    proto_parser_init(&parser);
    upload_state_t up = { 0u, 0u, 0u, 0u };
    uint32_t start_ms = systick_ticks();
    uint32_t led_ms   = start_ms;

    for (;;) {
        uint8_t b;
        while (uart_read_byte(UART_1, &b) == UART_OK) {
            proto_event_t ev = proto_parser_feed(&parser, b, systick_ticks());
            if (ev == PROTO_EV_FRAME) {
                stay_in_boot = 1;
                (void)gpio_toggle(GPIO_PORT_C, 13);
                if (handle_frame(&parser, &up) != 0) {
                    hand_over(IMAGE_FW_ADDR);
                }
            } else if (ev == PROTO_EV_BAD_CRC) {
                send_nack(0u, PROTO_NACK_BAD_CRC);
            } else if (ev == PROTO_EV_BAD_LEN) {
                send_nack(0u, PROTO_NACK_BAD_LEN);
            }
        }
        if (stay_in_boot == 0) {
            if (systick_elapsed(start_ms) >= BOOT_WAIT_MS) {
                put_str("starting app\r\n");
                blink(3u, 150u);
                hand_over(IMAGE_FW_ADDR);
            }
        } else if (systick_elapsed(led_ms) >= BLINK_MS) {
            led_ms = systick_ticks();
            (void)gpio_toggle(GPIO_PORT_C, 13);
        }
    }
}
