/* Milestone 1 test app: blinks the onboard LED (PC13) once per second.
 * Linked to run from 0x08004200, started by the bootloader. */
#include <stdint.h>
#include "rcc.h"
#include "systick.h"
#include "gpio.h"

int main(void)
{
    uint32_t hz = (rcc_init_72mhz() == RCC_OK) ? SYSCLK_HZ : 8000000u;
    (void)systick_init(hz, 1000u);
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);

    for (;;) {
        (void)gpio_toggle(GPIO_PORT_C, 13);
        systick_delay(500u);
    }
}
