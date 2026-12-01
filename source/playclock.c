// SPDX-License-Identifier: MIT
#include "playclock.h"

#include "metronome.h"

#define NS_PER_SECOND 1000000000ull

// Release stores and acquire loads: a reader that sees any part of a write
// sees the odd version before it too.
void sharedClockSet(SharedClock *s, const PlayClock *clock)
{
    uint32_t version = atomic_load_explicit(&s->version, memory_order_relaxed);
    atomic_store_explicit(&s->version, version + 1, memory_order_relaxed);
    atomic_store_explicit(&s->frame, clock->frame, memory_order_release);
    atomic_store_explicit(&s->tick_ns, clock->tick_ns, memory_order_release);
    atomic_store_explicit(&s->buffer, clock->buffer, memory_order_release);
    atomic_store_explicit(&s->version, version + 2, memory_order_release);
}

PlayClock sharedClockGet(SharedClock *s)
{
    for (;;) {
        uint32_t version = atomic_load_explicit(&s->version, memory_order_acquire);
        PlayClock c = {atomic_load_explicit(&s->frame, memory_order_acquire),
                       atomic_load_explicit(&s->tick_ns, memory_order_acquire),
                       atomic_load_explicit(&s->buffer, memory_order_acquire)};
        if (!(version & 1) && atomic_load_explicit(&s->version, memory_order_relaxed) == version)
            return c;
    }
}

int64_t playClockHeard(const PlayClock *clock, uint64_t now_ns)
{
    uint64_t since = now_ns > clock->tick_ns ? now_ns - clock->tick_ns : 0;
    uint64_t most = 2ull * clock->buffer;
    uint64_t frames = since > NS_PER_SECOND ? most : since * METRO_RATE / NS_PER_SECOND;
    return (int64_t)(clock->frame + (frames < most ? frames : most));
}
