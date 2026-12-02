// SPDX-License-Identifier: MIT
// A tone's frequency by the McLeod pitch method (the normalized square
// difference function, its first high peak, refined with a parabola), or the
// one nearest to a string's note. Measured on the console with mictest.
#pragma once

#include <stdbool.h>

#define PITCH_WINDOW 8192
#define PITCH_RATE 48000
#define PITCH_MIN_HZ 35
#define PITCH_MAX_HZ 2000
#define PITCH_LAG_MAX (PITCH_RATE / PITCH_MIN_HZ + 2)

typedef struct {
    float hz;        // 0: no tone.
    float clarity;   // 0 to 1: how periodic it is.
    bool overtones;  // Near a string's note, but what's heard repeats faster: only its overtones are.
} Pitch;

// What it works with: kept by the caller (one for each thread).
typedef struct {
    float x[PITCH_WINDOW];
    float nsdf[PITCH_LAG_MAX + 1];
} PitchWork;

// samples: PITCH_WINDOW of them, -1 to 1.
Pitch pitchDetect(PitchWork *w, const float *samples);
// The same, with no period longer than lowest_hz's: two strings together
// repeat like a lower note, which isn't one of them.
Pitch pitchDetectAbove(PitchWork *w, const float *samples, float lowest_hz);
// The same within reach cents of target_hz.
Pitch pitchDetectNear(PitchWork *w, const float *samples, float target_hz, float reach);
