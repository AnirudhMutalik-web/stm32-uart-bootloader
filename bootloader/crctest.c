/* Milestone 3 board test: CRC32 on the chip. Compare the printed numbers with tests/expected_crc.py */
#include <stdint.h>
#include "gpio.h"
#include "systick.h"
#include "uart.h"
#include "crc32.h"

#define CPU_HZ   8000000u               /* the chip's own 8 MHz clock; no PLL here */
#define APP_BASE 0x08004000u
#define APP_LEN  840u                   /* size of build/app.bin from milestone 1 */
#define FULL_LEN 48128u                 /* the whole 47 KB app area */

static uint8_t buf[1024];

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

static void run(void)
{
    uint32_t c = crc32_update(0u, (const uint8_t *)"123456789", 9u);
    put_str("\r\nA  crc of 123456789      = "); put_hex(c);
    put_str((c == 0xCBF43926u) ? "  PASS (known value)\r\n" : "  FAIL (known value)\r\n");

    for (uint32_t i = 0u; i < 1024u; i++) { buf[i] = (uint8_t)((i * 7u + 1u) & 0xFFu); }
    uint32_t whole = crc32_update(0u, buf, 1024u);
    put_str("B  crc of pattern 1024 B = "); put_hex(whole); put_str("\r\n");

    uint32_t part = crc32_update(0u, buf, 313u);
    part = crc32_update(part, buf + 313u, 1024u - 313u);
    put_str("C  chained (313+711) crc = "); put_hex(part);
    put_str((part == whole) ? "  PASS (same as B)\r\n" : "  FAIL (differs from B)\r\n");

    c = crc32_update(0u, (const uint8_t *)APP_BASE, APP_LEN);
    put_str("D  crc of app 840 B      = "); put_hex(c); put_str("  (compare with Python)\r\n");

    uint32_t t0 = systick_ticks();
    c = crc32_update(0u, (const uint8_t *)APP_BASE, FULL_LEN);
    uint32_t ms = systick_elapsed(t0);
    put_str("E  crc of 47 KB area     = "); put_hex(c);
    put_str("  (timing only) took "); put_dec(ms); put_str(" ms at 8 MHz\r\n");
}

int main(void)
{
    (void)systick_init(CPU_HZ, 1000u);
    (void)uart_init(UART_1, 115200u, CPU_HZ);
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);

    uint8_t key;
    for (;;) {                                   /* wait for any key, so PuTTY is open first */
        put_str("crc test ready: press any key in PuTTY\r\n");
        systick_delay(1000u);
        if (uart_read_byte(UART_1, &key) == UART_OK) { break; }
    }
    run();
    for (;;) {
        (void)gpio_toggle(GPIO_PORT_C, 13);
        systick_delay(500u);
    }
}
