// SPDX-License-Identifier: MIT
#include "micring.h"

#define SCALE (1.0f / 65536.0f)  // Two channels of 16 bits, averaged.

void micRingWrite(MicRing *r, const int16_t *stereo, int frames)
{
    uint64_t at = atomic_load_explicit(&r->written, memory_order_relaxed);
    // Said first, in the one order every thread sees: who reads samples this
    // writes over finds out.
    atomic_store(&r->claimed, at + (uint64_t)frames);
    for (int i = 0; i < frames; i++) {
        float v = ((float)stereo[i * 2] + (float)stereo[i * 2 + 1]) * SCALE;
        atomic_store_explicit(&r->samples[(at + (uint64_t)i) % MIC_RING], v, memory_order_release);
    }
    atomic_store_explicit(&r->written, at + (uint64_t)frames, memory_order_release);
}

uint64_t micRingWritten(const MicRing *r)
{
    return atomic_load_explicit(&r->written, memory_order_acquire);
}

bool micRingRead(const MicRing *r, uint64_t end, float *out, int count)
{
    if (count < 0 || (uint64_t)count > end || end > micRingWritten(r))
        return false;
    uint64_t start = end - (uint64_t)count;
    for (int i = 0; i < count; i++)
        out[i] = atomic_load_explicit(&r->samples[(start + (uint64_t)i) % MIC_RING], memory_order_acquire);
    return atomic_load(&r->claimed) <= start + MIC_RING;
}

void micRingClear(MicRing *r)
{
    for (int i = 0; i < MIC_RING; i++)
        atomic_store_explicit(&r->samples[i], 0.0f, memory_order_relaxed);
    atomic_store(&r->claimed, 0);
    atomic_store(&r->written, 0);
}
