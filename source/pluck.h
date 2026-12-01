// SPDX-License-Identifier: MIT
// A plucked string's note, from the pitch read every PLUCK_HOP samples: the
// console's microphone only lets its first half second to two through, and
// some readings jump (an octave off). So readings count from the attack on,
// and only those that agree make a note. Pure.
#pragma once

#include <stdbool.h>

#include "pitch.h"

#define PLUCK_HOP 1024       // Samples (21 ms) between readings.
#define PLUCK_READINGS 9     // The last ones of a pluck that count.

typedef enum {
    PLUCK_IDLE,       // Nothing plucked lately.
    PLUCK_LISTENING,  // A pluck began: not enough yet.
    PLUCK_STEADY,     // Its note, while it sounds.
    PLUCK_HELD,       // The last one's note, after it.
    PLUCK_UNCLEAR,    // It ended, or goes on, with no note to trust.
} PluckState;

typedef struct {
    float floor_db;      // The quiet there is between plucks.
    float levels[4];     // The last levels.
    bool started, loud;
    int since_onset;     // Hops since the pluck began; -1 before the first.
    int since_loud;      // Hops since it was last loud.
    float cents[PLUCK_READINGS];  // Its readings, over 440 Hz.
    bool overtones[PLUCK_READINGS];
    int count, next;
    float peak_db;       // The loudest it was,
    float loudest_db;    // how far over the quiet that is,
    PluckState before;   // and what was said before it began.
    bool steady_once;    // This pluck's note has been read:
    float attack_cents;  // the first one, over 440 Hz.
    // What it says.
    PluckState state;
    float hz;            // The note's; 0 if none.
    float spread;        // Cents its readings are apart, at most, to each side.
    bool by_overtones;   // Most readings were.
} Pluck;

void pluckReset(Pluck *p);
// One hop: the level of its samples (dB, 0 is full) and the pitch of the window that ends with it.
void pluckFeed(Pluck *p, float level_db, const Pitch *pitch);
// False if a hop this loud needs no pitch read: nothing sounds (pass one without a tone).
bool pluckNeedsPitch(const Pluck *p, float level_db);
// The level of count samples in dB; -120 for silence.
float pluckLevel(const float *samples, int count);
