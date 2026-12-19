/* Milestone 2 flash test. Runs INSTEAD of the real bootloader.
 * Waits for a key in PuTTY (USART1, 115200), runs the tests on the page at 0x0800FC00,
 * then prints the result once per second. */
#include <stdint.h>
#include <stddef.h>
#include "gpio.h"
#include "systick.h"
#include "uart.h"
#include "flash.h"
#include "stm32f103_regs.h"

#define TEST_PAGE 0x0800FC00u
#define CPU_HZ    8000000u              /* the chip's own 8 MHz clock; we do not start the PLL here */

static uint32_t n_pass, n_fail;
static uint8_t  buf[FLASH_PAGE_SIZE];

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

static void check(const char *name, int ok, uint32_t code)
{
    if (ok) {
        n_pass++;
        put_str("PASS  "); put_str(name); put_str("\r\n");
    } else {
        n_fail++;
        put_str("FAIL  "); put_str(name); put_str("  code="); put_dec(code); put_str("\r\n");
    }
}

static uint8_t pattern(uint32_t i) { return (uint8_t)((i * 7u + 1u) & 0xFFu); }

static int page_is_blank(void)
{
    uint8_t b[64];
    for (uint32_t off = 0u; off < FLASH_PAGE_SIZE; off += 64u) {
        flash_read(TEST_PAGE + off, b, 64u);
        for (uint32_t i = 0u; i < 64u; i++) { if (b[i] != 0xFFu) { return 0; } }
    }
    return 1;
}

static int page_matches_pattern(uint32_t len)
{
    uint8_t b[64];
    for (uint32_t off = 0u; off < len; off += 64u) {
        uint32_t n = ((len - off) < 64u) ? (len - off) : 64u;
        flash_read(TEST_PAGE + off, b, n);
        for (uint32_t i = 0u; i < n; i++) { if (b[i] != pattern(off + i)) { return 0; } }
    }
    return 1;
}

static void expect(const char *name, flash_status_t got, flash_status_t want)
{
    check(name, got == want, (uint32_t)got);
}

static void run_tests(void)
{
    flash_status_t st;
    uint32_t boot_before = *(volatile uint32_t *)0x08000000u;
    uint32_t app_before  = *(volatile uint32_t *)0x08004000u;
    n_pass = 0u; n_fail = 0u;

    put_str("\r\n--- flash tests on page "); put_hex(TEST_PAGE); put_str(" ---\r\n");

    st = flash_erase_page(TEST_PAGE);
    expect("erase test page", st, FLASH_OK);
    check("page reads all 0xFF", page_is_blank(), 0u);
    check("flash locked again after erase", (FLASH->CR & FLASH_CR_LOCK) != 0u, 0u);

    for (uint32_t i = 0u; i < 16u; i++) { buf[i] = pattern(i); }
    st = flash_program(TEST_PAGE, buf, 16u);
    expect("program 16 bytes", st, FLASH_OK);
    check("16 bytes read back correctly", page_matches_pattern(16u), 0u);
    check("flash locked again after program", (FLASH->CR & FLASH_CR_LOCK) != 0u, 0u);

    for (uint32_t i = 0u; i < 16u; i++) { buf[i] = 0x77u; }
    st = flash_program(TEST_PAGE, buf, 16u);
    expect("write without erase is refused by chip", st, FLASH_ERR_HW);
    check("old data still intact", page_matches_pattern(16u), 0u);

    expect("erase inside bootloader refused",  flash_erase_page(0x08000000u), FLASH_ERR_RANGE);
    expect("erase just below app refused",     flash_erase_page(0x08003C00u), FLASH_ERR_RANGE);
    expect("erase at 64 KB limit refused",     flash_erase_page(0x08010000u), FLASH_ERR_RANGE);
    expect("erase unaligned address refused",  flash_erase_page(TEST_PAGE + 16u), FLASH_ERR_ALIGN);
    expect("program in bootloader refused",    flash_program(0x08000000u, buf, 2u), FLASH_ERR_RANGE);
    expect("program odd address refused",      flash_program(TEST_PAGE + 1u, buf, 2u), FLASH_ERR_ALIGN);
    expect("program odd length refused",       flash_program(TEST_PAGE, buf, 3u), FLASH_ERR_ALIGN);
    expect("program past 64 KB refused",       flash_program(0x0800FFF0u, buf, 32u), FLASH_ERR_RANGE);
    expect("program NULL data refused",        flash_program(TEST_PAGE, NULL, 2u), FLASH_ERR_RANGE);

    st = flash_erase_page(TEST_PAGE);
    expect("erase again", st, FLASH_OK);
    check("page blank again", page_is_blank(), 0u);

    for (uint32_t i = 0u; i < FLASH_PAGE_SIZE; i++) { buf[i] = pattern(i); }
    st = flash_program(TEST_PAGE, buf, FLASH_PAGE_SIZE);
    expect("program full 1 KB page", st, FLASH_OK);
    check("full page read back correctly", page_matches_pattern(FLASH_PAGE_SIZE), 0u);

    st = flash_erase_page(TEST_PAGE);
    expect("final erase", st, FLASH_OK);
    check("page blank at the end", page_is_blank(), 0u);

    check("bootloader first word unchanged", *(volatile uint32_t *)0x08000000u == boot_before, 0u);
    check("app first word unchanged",        *(volatile uint32_t *)0x08004000u == app_before, 0u);
    put_str("app first word = "); put_hex(app_before); put_str("  (expect 0x20005000)\r\n");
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
        put_str("flash test ready: press any key in PuTTY\r\n");
        systick_delay(1000u);
        if (uart_read_byte(UART_1, &key) == UART_OK) { break; }
    }

    run_tests();

    for (;;) {                                   /* repeat the summary, so a late PuTTY still sees it */
        put_str("DONE  pass="); put_dec(n_pass);
        put_str("  fail="); put_dec(n_fail);
        put_str((n_fail == 0u) ? "  ALL PASS\r\n" : "  SOME FAILED\r\n");
        for (uint32_t k = 0u; k < 4u; k++) {
            (void)gpio_toggle(GPIO_PORT_C, 13);
            systick_delay((n_fail == 0u) ? 250u : 60u);
        }
    }
}
