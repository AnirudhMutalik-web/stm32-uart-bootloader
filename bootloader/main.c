/* Milestone 1 bootloader: blink 3 times, then jump to the app at 0x08004000. */
#include <stdint.h>
#include "gpio.h"

#define APP_BASE 0x08004000u
#define SCB_VTOR (*(volatile uint32_t *)0xE000ED08u)

static void crude_delay(void)
{
    for (volatile uint32_t i = 0u; i < 200000u; i++) { }   /* about 150 ms at 8 MHz */
}

static void jump_to_app(uint32_t base)
{
    uint32_t sp    = *(volatile uint32_t *)base;
    uint32_t reset = *(volatile uint32_t *)(base + 4u);

    SCB_VTOR = base;                         /* app's vector table */
    __asm volatile ("dsb\n isb" ::: "memory");
    __asm volatile ("msr msp, %0\n bx %1" : : "r"(sp), "r"(reset) : "memory");
    for (;;) { }
}

int main(void)
{
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);
    for (int n = 0; n < 3; n++) {
        (void)gpio_write(GPIO_PORT_C, 13, 0u);   /* LED on (active low) */
        crude_delay();
        (void)gpio_write(GPIO_PORT_C, 13, 1u);   /* LED off */
        crude_delay();
    }

    uint32_t sp = *(volatile uint32_t *)APP_BASE;
    if ((sp & 0x2FFE0000u) != 0x20000000u) {     /* not a RAM address: no app here */
        for (;;) { }
    }
    jump_to_app(APP_BASE);
}
