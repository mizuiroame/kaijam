// SPDX-License-Identifier: MIT
// The tuner's listening: takes the microphone's samples a hop at a time, and
// says what was plucked. Its thread calls tunerStep; the app's takes readings
// and sets the string looked for.
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "micring.h"
#include "pitch.h"
#include "pluck.h"
#include "spsc.h"

#define TUNER_REACH_CENTS 200.0f  // How far from the chosen string's note it's looked for.
#define TUNER_READINGS 64

typedef struct {
    PluckState state;
    float hz;         // 0 if none.
    float spread;     // Cents.
    float level_db;   // Of the last hop.
    bool overtones;
    float target_hz;  // The string it was looked for (0: any note).
} TunerReading;

typedef struct {
    // The listening thread's.
    PitchWork work;
    float window[PITCH_WINDOW];
    Pluck pluck;
    uint64_t next;    // Where the next hop ends.
    float target;     // As it was last time.
    // Shared.
    _Atomic float target_hz;
    _Atomic float lowest_hz;
    Spsc readings;
    TunerReading items[TUNER_READINGS];
} Tuner;

// Before its thread starts.
void tunerInit(Tuner *t);
// The app's thread: the chosen string's frequency, or 0 for any note.
void tunerSetTarget(Tuner *t, float hz);
// The app's thread: the lowest note looked for with none chosen (its lowest string's, less some), or 0 for any.
void tunerSetLowest(Tuner *t, float hz);
// The app's thread: the next reading. False if there's none.
bool tunerNext(Tuner *t, TunerReading *out);
// The listening thread: every whole hop that came. How many it read.
int tunerStep(Tuner *t, const MicRing *ring);
