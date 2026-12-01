// SPDX-License-Identifier: MIT
// The tempo of someone tapping: the median of the last intervals.
#pragma once

#include <stdint.h>

#define TAP_INTERVALS 8
#define TAP_RESET_NS 3500000000ull  // A longer pause starts again (at 20 bpm taps are 3 s apart).
#define TAP_BOUNCE_NS 100000000ull  // Closer than this is the same tap.

typedef struct {
    uint64_t intervals[TAP_INTERVALS];
    int count;         // Intervals kept.
    int next;          // Where the next one goes.
    uint64_t last_ns;  // 0: no tap yet.
} TapTempo;

void tapReset(TapTempo *t);
// A tap at now_ns. The tempo so far (METRO_BPM_MIN to METRO_BPM_MAX), or 0
// until there are two taps.
int tapAdd(TapTempo *t, uint64_t now_ns);
