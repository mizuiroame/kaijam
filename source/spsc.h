// SPDX-License-Identifier: MIT
// A queue from exactly one thread to exactly one other, without locks or
// memory: it can be used from the sound thread. Pushing to a full queue fails,
// and nothing is ever overwritten.
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    unsigned char *items;        // Room for capacity items of item_size bytes.
    size_t item_size;
    uint32_t capacity;           // A power of two.
    _Atomic uint32_t head;       // Items taken so far (the reader's).
    _Atomic uint32_t tail;       // Items pushed so far (the writer's).
} Spsc;

// storage: capacity items (a power of two) of item_size bytes, kept by the caller.
void spscInit(Spsc *q, void *storage, size_t item_size, uint32_t capacity);
// The writing thread. False if it's full.
bool spscPush(Spsc *q, const void *item);
// The reading thread. False if it's empty.
bool spscPop(Spsc *q, void *item);
