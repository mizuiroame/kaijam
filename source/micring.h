// SPDX-License-Identifier: MIT
// The microphone's last moments, in memory only: the capture thread writes
// over the oldest samples, another thread copies out the newest ones. No
// sound is kept after the microphone closes (micRingClear), nor written anywhere.
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define MIC_RING 65536  // Samples (a power of two): 1.4 seconds.

typedef struct {
    _Atomic float samples[MIC_RING];
    _Atomic uint64_t claimed;  // Up to here may be being written,
    _Atomic uint64_t written;  // and up to here is written.
} MicRing;

// The capture thread: frames of two 16-bit channels, as one channel of -1 to 1.
void micRingWrite(MicRing *r, const int16_t *stereo, int frames);
// Any thread: how many samples have come since it was cleared.
uint64_t micRingWritten(const MicRing *r);
// The count samples before end. False if they aren't there yet, or were
// written over (even while copying).
bool micRingRead(const MicRing *r, uint64_t end, float *out, int count);
// Wipes it: only when no thread uses it.
void micRingClear(MicRing *r);
