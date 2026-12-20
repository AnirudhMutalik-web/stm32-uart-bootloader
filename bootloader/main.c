/* Milestone 5 bootloader: check the app image. Run it if it is good, refuse it if it is not.
 * Runs on the chip's own 8 MHz clock (no PLL). Messages go to USART1, 115200 baud. */
#include <stdint.h>
#include "gpio.h"
#include "systick.h"
#include "uart.h"
#include "image.h"
#include "stm32f103_regs.h"

#define CPU_HZ          8000000u
#define SCB_VTOR        (*(volatile uint32_t *)0xE000ED08u)
#define SCB_ICSR        (*(volatile uint32_t *)0xE000ED04u)
#define ICSR_PENDSTCLR  (1u << 25)
#define NVIC_ICER(n)    (*(volatile uint32_t *)(0xE000E180u + 4u * (n)))
#define NVIC_ICPR(n)    (*(volatile uint32_t *)(0xE000E280u + 4u * (n)))
#define USART_SR_TC_BIT (1u << 6)
#define RST_USED        ((1u << 2) | (1u << 4) | (1u << 14))   /* GPIOA, GPIOC, USART1 */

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

    for (uint32_t i = 0u; i < 100000u; i++) {        /* let the last message leave the wire */
        if ((USART1->SR & USART_SR_TC_BIT) != 0u) { break; }
    }
    __asm volatile ("cpsid i" ::: "memory");
    SysTick->CTRL = 0u;                              /* SysTick off */
    SysTick->VAL = 0u;
    SCB_ICSR = ICSR_PENDSTCLR;                       /* forget a pending SysTick */
    for (uint32_t n = 0u; n < 8u; n++) {             /* every interrupt off and not pending */
        NVIC_ICER(n) = 0xFFFFFFFFu;
        NVIC_ICPR(n) = 0xFFFFFFFFu;
    }
    RCC->APB2RSTR |= RST_USED;                       /* reset the peripherals we used */
    RCC->APB2RSTR &= ~RST_USED;
    SCB_VTOR = fw_addr;                              /* the app's vector table */
    __asm volatile ("dsb\n isb" ::: "memory");
    __asm volatile ("cpsie i\n msr msp, %0\n bx %1" : : "r"(sp), "r"(reset) : "memory");
    for (;;) { }
}

int main(void)
{
    (void)systick_init(CPU_HZ, 1000u);
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);
    (void)gpio_write(GPIO_PORT_C, 13, 1u);
    (void)uart_init(UART_1, 115200u, CPU_HZ);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);

    put_str("\r\nFWI1 bootloader (milestone 5)\r\n");

    image_status_t st = image_check((const uint8_t *)IMAGE_HEADER_ADDR, IMAGE_HEADER_ADDR);
    if (st == IMAGE_OK) {
        const volatile uint32_t *h = (const volatile uint32_t *)IMAGE_HEADER_ADDR;
        put_str("image ok: "); put_dec(h[1]);
        put_str(" bytes, crc32 "); put_hex(h[2]);
        put_str("\r\nstarting app\r\n");
        blink(3u, 150u);
        hand_over(IMAGE_FW_ADDR);
    }

    for (uint32_t n = 0u;; n++) {                    /* refused: blink fast, repeat the reason every 2 s */
        if ((n % 20u) == 0u) {
            put_str("image refused: "); put_str(image_status_text(st)); put_str("\r\n");
        }
        (void)gpio_toggle(GPIO_PORT_C, 13);
        systick_delay(100u);
    }
}
