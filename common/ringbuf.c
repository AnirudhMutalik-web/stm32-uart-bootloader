#include "ringbuf.h"

bool ringbuf_init(ringbuf_t *rb, uint8_t *storage, uint32_t size)
{
    if (rb == 0 || storage == 0 || size == 0u || (size & (size - 1u)) != 0u) return false;
    rb->buf  = storage;
    rb->mask = size - 1u;
    rb->head = 0u;
    rb->tail = 0u;
    return true;
}

uint32_t ringbuf_count(const ringbuf_t *rb) { return rb->head - rb->tail; }

bool ringbuf_push(ringbuf_t *rb, uint8_t byte)
{
    uint32_t head = rb->head;
    if ((head - rb->tail) > rb->mask) return false;     /* count == size -> full */
    rb->buf[head & rb->mask] = byte;
    rb->head = head + 1u;                               /* publish after the data is written */
    return true;
}

bool ringbuf_pop(ringbuf_t *rb, uint8_t *byte)
{
    uint32_t tail = rb->tail;
    if (rb->head == tail) return false;
    *byte = rb->buf[tail & rb->mask];
    rb->tail = tail + 1u;
    return true;
}
