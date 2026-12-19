#ifndef UART_H
#define UART_H
#include <stdint.h>
#include <stddef.h>

typedef enum { UART_1 = 0, UART_2, UART_3, UART_COUNT } uart_id_t;

typedef enum {
    UART_OK = 0,
    UART_ERR_PARAM,
    UART_ERR_TIMEOUT,
    UART_ERR_EMPTY
} uart_status_t;

typedef struct {
    uint32_t overrun, framing, noise, parity;  /* hardware error flags seen in the RX ISR */
    uint32_t rx_overflow;                      /* bytes dropped because the software ring was full */
} uart_stats_t;

/* pclk_hz: 72000000 for USART1 (APB2), 36000000 for USART2/3 (APB1).
 * The caller configures the TX/RX pins with the GPIO driver. 8N1, RX interrupt enabled. */
uart_status_t uart_init(uart_id_t id, uint32_t baud, uint32_t pclk_hz);

/* TX is polled with a bounded wait; a stuck peripheral returns UART_ERR_TIMEOUT instead of hanging. */
uart_status_t uart_write_byte(uart_id_t id, uint8_t byte);
uart_status_t uart_write(uart_id_t id, const uint8_t *data, size_t len);

/* RX is non-blocking and fed by the ISR through a software ring buffer. */
uart_status_t uart_read_byte(uart_id_t id, uint8_t *byte);   /* UART_ERR_EMPTY if nothing waiting */
uint32_t uart_available(uart_id_t id);
uart_status_t uart_get_stats(uart_id_t id, uart_stats_t *out);

void uart_irq_handler(uart_id_t id);   /* called by the USARTx_IRQHandler functions */
void USART1_IRQHandler(void);
void USART2_IRQHandler(void);
void USART3_IRQHandler(void);
#endif
