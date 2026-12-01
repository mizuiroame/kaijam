// SPDX-License-Identifier: MIT
// Which sample is being heard. The sound thread says so each time a buffer
// has been played; between two, time goes on by the system's clock.
#pragma once

#include <stdatomic.h>
#include <stdint.h>

typedef struct {
    uint64_t frame;    // Samples heard up to this one
    uint64_t tick_ns;  // at this time.
    uint32_t buffer;   // The size of the buffers: the count moves by these.
} PlayClock;

// The same, shared between the sound thread and any other, without a lock.
typedef struct {
    _Atomic uint32_t version;  // Odd while it's being written.
    _Atomic uint64_t frame, tick_ns;
    _Atomic uint32_t buffer;
} SharedClock;

void sharedClockSet(SharedClock *s, const PlayClock *clock);
PlayClock sharedClockGet(SharedClock *s);

// The sample being heard at now_ns: the clock's, moved on by the time since
// (never over two buffers more: a pause isn't music).
int64_t playClockHeard(const PlayClock *clock, uint64_t now_ns);
