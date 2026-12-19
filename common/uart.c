#include "uart.h"
#include "ringbuf.h"
#include "stm32f103_regs.h"

#define RX_BUF_SIZE   128u
#define TX_POLL_LIMIT 100000u
#define BRR_MIN       16u        /* USARTDIV mantissa must be >= 1 */
#define BRR_MAX       0xFFFFu

static uint8_t       rx_storage[UART_COUNT][RX_BUF_SIZE];
static ringbuf_t     rx_ring[UART_COUNT];
static uart_stats_t  stats[UART_COUNT];

static USART_TypeDef *usart_base(uart_id_t id)
{
    switch (id) {
    case UART_1: return USART1;
    case UART_2: return USART2;
    case UART_3: return USART3;
    default:     return 0;
    }
}

uart_status_t uart_init(uart_id_t id, uint32_t baud, uint32_t pclk_hz)
{
    USART_TypeDef *u = usart_base(id);
    if (u == 0 || baud == 0u || pclk_hz == 0u) return UART_ERR_PARAM;

    /* On the F1, BRR = fPCLK / baud (16 x USARTDIV, mantissa in [15:4], fraction in [3:0]). Rounded. */
    uint32_t brr = (pclk_hz + baud / 2u) / baud;
    if (brr < BRR_MIN || brr > BRR_MAX) return UART_ERR_PARAM;

    if (id == UART_1) RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    else              RCC->APB1ENR |= RCC_APB1ENR_USART2EN << ((uint32_t)id - 1u);

    (void)ringbuf_init(&rx_ring[id], rx_storage[id], RX_BUF_SIZE);
    stats[id] = (uart_stats_t){0};

    u->CR1 = 0u;
    u->BRR = brr;
    u->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    uint32_t irqn = 37u + (uint32_t)id;               /* USART1 = 37, USART2 = 38, USART3 = 39 */
    NVIC->ISER[irqn >> 5] = 1u << (irqn & 31u);
    return UART_OK;
}

uart_status_t uart_write_byte(uart_id_t id, uint8_t byte)
{
    USART_TypeDef *u = usart_base(id);
    if (u == 0) return UART_ERR_PARAM;
    for (uint32_t i = 0; i < TX_POLL_LIMIT; i++) {
        if (u->SR & USART_SR_TXE) {
            u->DR = byte;
            return UART_OK;
        }
    }
    return UART_ERR_TIMEOUT;
}

uart_status_t uart_write(uart_id_t id, const uint8_t *data, size_t len)
{
    if (usart_base(id) == 0 || (data == 0 && len > 0u)) return UART_ERR_PARAM;
    for (size_t i = 0; i < len; i++) {
        uart_status_t st = uart_write_byte(id, data[i]);
        if (st != UART_OK) return st;
    }
    return UART_OK;
}

uart_status_t uart_read_byte(uart_id_t id, uint8_t *byte)
{
    if (id >= UART_COUNT || byte == 0) return UART_ERR_PARAM;
    return ringbuf_pop(&rx_ring[id], byte) ? UART_OK : UART_ERR_EMPTY;
}

uint32_t uart_available(uart_id_t id)
{
    return (id < UART_COUNT) ? ringbuf_count(&rx_ring[id]) : 0u;
}

uart_status_t uart_get_stats(uart_id_t id, uart_stats_t *out)
{
    if (id >= UART_COUNT || out == 0) return UART_ERR_PARAM;
    *out = stats[id];
    return UART_OK;
}

void uart_irq_handler(uart_id_t id)
{
    const USART_TypeDef *u = usart_base(id);   /* only read here: SR, then DR */
    if (u == 0) return;

    uint32_t sr = u->SR;
    if ((sr & (USART_SR_RXNE | USART_SR_ORE)) == 0u) return;

    uint8_t data = (uint8_t)u->DR;      /* reading SR then DR also clears the error flags */

    if (sr & (USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE)) {
        if (sr & USART_SR_ORE) stats[id].overrun++;
        if (sr & USART_SR_FE)  stats[id].framing++;
        if (sr & USART_SR_NE)  stats[id].noise++;
        if (sr & USART_SR_PE)  stats[id].parity++;
        return;                         /* a byte received with an error is never trusted */
    }
    if (!ringbuf_push(&rx_ring[id], data)) stats[id].rx_overflow++;
}

void USART1_IRQHandler(void) { uart_irq_handler(UART_1); }
void USART2_IRQHandler(void) { uart_irq_handler(UART_2); }
void USART3_IRQHandler(void) { uart_irq_handler(UART_3); }
