// SPDX-License-Identifier: MIT
// The console's microphone, for the tuner only. It's open only between
// micOpen and micClose; its samples stay in memory, are written over within
// a second and a half, and are wiped when it closes. Nothing is saved or sent.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "tuner.h"

typedef struct {
    bool open;
    bool failed;        // It stopped by itself: close it.
    const char *step;   // What failed last (English, for the diagnostics), or "".
    uint32_t code;      // The system's error.
    int gaps;           // Blocks that came over 15 ms after the one before.
    int stalls;         // Waits with no sound.
    uint64_t written;   // Samples so far.
    unsigned slowest_us;  // The longest a hop took the tuner.
} MicStatus;

// Opens it, and listens on two threads: one only takes the sound, the other
// is the tuner's. False (and why, in the status) if it can't be.
bool micOpen(Tuner *tuner);
void micClose(void);
MicStatus micStatus(void);
