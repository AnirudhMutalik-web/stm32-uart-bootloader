#ifndef GPIO_H
#define GPIO_H

#include <stdint.h>

typedef enum { GPIO_PORT_A = 0, GPIO_PORT_B, GPIO_PORT_C, GPIO_PORT_COUNT } gpio_port_t;

typedef enum {
    GPIO_MODE_ANALOG = 0,
    GPIO_MODE_INPUT_FLOATING,
    GPIO_MODE_INPUT_PULLUP,
    GPIO_MODE_INPUT_PULLDOWN,
    GPIO_MODE_OUTPUT_PP,
    GPIO_MODE_OUTPUT_OD,
    GPIO_MODE_AF_PP,
    GPIO_MODE_AF_OD
} gpio_mode_t;

typedef enum { GPIO_SPEED_2MHZ = 0, GPIO_SPEED_10MHZ, GPIO_SPEED_50MHZ } gpio_speed_t;

typedef enum { GPIO_OK = 0, GPIO_ERR_PARAM } gpio_status_t;

/* Enables the port clock and configures one pin. Speed is ignored for inputs. */
gpio_status_t gpio_init(gpio_port_t port, uint8_t pin, gpio_mode_t mode, gpio_speed_t speed);
gpio_status_t gpio_write(gpio_port_t port, uint8_t pin, uint8_t level);  /* atomic via BSRR/BRR */
gpio_status_t gpio_toggle(gpio_port_t port, uint8_t pin);
gpio_status_t gpio_read(gpio_port_t port, uint8_t pin, uint8_t *level);

#endif
