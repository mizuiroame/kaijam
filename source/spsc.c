// SPDX-License-Identifier: MIT
#include "spsc.h"

#include <string.h>

void spscInit(Spsc *q, void *storage, size_t item_size, uint32_t capacity)
{
    q->items = storage;
    q->item_size = item_size;
    q->capacity = capacity;
    atomic_store(&q->head, 0);
    atomic_store(&q->tail, 0);
}

static unsigned char *slot(const Spsc *q, uint32_t at)
{
    return q->items + (size_t)(at & (q->capacity - 1)) * q->item_size;
}

bool spscPush(Spsc *q, const void *item)
{
    uint32_t tail = atomic_load_explicit(&q->tail, memory_order_relaxed);
    if (tail - atomic_load_explicit(&q->head, memory_order_acquire) >= q->capacity)
        return false;
    memcpy(slot(q, tail), item, q->item_size);
    atomic_store_explicit(&q->tail, tail + 1, memory_order_release);
    return true;
}

bool spscPop(Spsc *q, void *item)
{
    uint32_t head = atomic_load_explicit(&q->head, memory_order_relaxed);
    if (atomic_load_explicit(&q->tail, memory_order_acquire) == head)
        return false;
    memcpy(item, slot(q, head), q->item_size);
    atomic_store_explicit(&q->head, head + 1, memory_order_release);
    return true;
}
