#ifndef RINGBUF_H
#define RINGBUF_H
#include <stdint.h>
#include <stdbool.h>

/* Single-producer / single-consumer byte FIFO (producer = ISR, consumer = main loop).
 * head is written only by the producer and tail only by the consumer, so no lock is needed
 * on a single-core Cortex-M. Indices are free-running; size must be a power of two so the
 * 32-bit wrap-around stays consistent with the index mask. */
typedef struct {
    uint8_t *buf;
    uint32_t mask;
    volatile uint32_t head;
    volatile uint32_t tail;
} ringbuf_t;

bool ringbuf_init(ringbuf_t *rb, uint8_t *storage, uint32_t size);  /* false if size is 0 / not 2^n */
bool ringbuf_push(ringbuf_t *rb, uint8_t byte);                     /* false if full  */
bool ringbuf_pop(ringbuf_t *rb, uint8_t *byte);                     /* false if empty */
uint32_t ringbuf_count(const ringbuf_t *rb);
#endif
