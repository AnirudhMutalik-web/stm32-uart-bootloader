#include "gpio.h"
#include "stm32f103_regs.h"

#define PIN_COUNT 16u

static GPIO_TypeDef *port_base(gpio_port_t port)
{
    switch (port) {
    case GPIO_PORT_A: return GPIOA;
    case GPIO_PORT_B: return GPIOB;
    case GPIO_PORT_C: return GPIOC;
    default:          return 0;
    }
}

/* F1 pin config nibble = CNF[1:0] << 2 | MODE[1:0] (RM0008 sec. 9.2.1) */
static uint32_t config_nibble(gpio_mode_t mode, gpio_speed_t speed)
{
    static const uint32_t speed_bits[] = { 0x2u, 0x1u, 0x3u }; /* 2, 10, 50 MHz */
    uint32_t m = speed_bits[speed];

    switch (mode) {
    case GPIO_MODE_ANALOG:         return 0x0u;
    case GPIO_MODE_INPUT_FLOATING: return 0x4u;
    case GPIO_MODE_INPUT_PULLUP:
    case GPIO_MODE_INPUT_PULLDOWN: return 0x8u;
    case GPIO_MODE_OUTPUT_PP:      return m;                 /* CNF = 00 */
    case GPIO_MODE_OUTPUT_OD:      return (0x1u << 2) | m;
    case GPIO_MODE_AF_PP:          return (0x2u << 2) | m;
    case GPIO_MODE_AF_OD:          return (0x3u << 2) | m;
    default:                       return 0x4u;
    }
}

gpio_status_t gpio_init(gpio_port_t port, uint8_t pin, gpio_mode_t mode, gpio_speed_t speed)
{
    GPIO_TypeDef *g = port_base(port);
    if (g == 0 || pin >= PIN_COUNT || mode > GPIO_MODE_AF_OD || speed > GPIO_SPEED_50MHZ)
        return GPIO_ERR_PARAM;

    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN << (uint32_t)port;

    /* Pull direction is selected through ODR; set it before enabling the input. */
    if (mode == GPIO_MODE_INPUT_PULLUP)   g->BSRR = 1u << pin;
    if (mode == GPIO_MODE_INPUT_PULLDOWN) g->BRR  = 1u << pin;

    volatile uint32_t *cr = (pin < 8u) ? &g->CRL : &g->CRH;
    uint32_t shift = (uint32_t)(pin & 7u) * 4u;
    *cr = (*cr & ~(0xFu << shift)) | (config_nibble(mode, speed) << shift);
    return GPIO_OK;
}

gpio_status_t gpio_write(gpio_port_t port, uint8_t pin, uint8_t level)
{
    GPIO_TypeDef *g = port_base(port);
    if (g == 0 || pin >= PIN_COUNT) return GPIO_ERR_PARAM;
    if (level) g->BSRR = 1u << pin; else g->BRR = 1u << pin;
    return GPIO_OK;
}

gpio_status_t gpio_toggle(gpio_port_t port, uint8_t pin)
{
    const GPIO_TypeDef *g = port_base(port);
    if (g == 0 || pin >= PIN_COUNT) return GPIO_ERR_PARAM;
    return gpio_write(port, pin, (g->ODR & (1u << pin)) ? (uint8_t)0 : (uint8_t)1);
}

gpio_status_t gpio_read(gpio_port_t port, uint8_t pin, uint8_t *level)
{
    const GPIO_TypeDef *g = port_base(port);
    if (g == 0 || pin >= PIN_COUNT || level == 0) return GPIO_ERR_PARAM;
    *level = (g->IDR & (1u << pin)) ? 1u : 0u;
    return GPIO_OK;
}
