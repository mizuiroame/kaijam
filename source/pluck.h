// SPDX-License-Identifier: MIT
// A plucked string's note, from the pitch read every PLUCK_HOP samples: the
// console's microphone only lets its first half second to two through, opens
// and closes while it rings, and some readings jump (an overtone is left). So
// readings that agree make a note, and the note stays while the string rings:
// an overtone of it doesn't move it, and what shows moves smoothly. Another
// attack, or another note that insists, changes it. Pure.
#pragma once

#include <stdbool.h>

#include "pitch.h"

#define PLUCK_HOP 1024       // Samples (21 ms) between readings.
#define PLUCK_READINGS 9     // The last ones that count.

typedef enum {
    PLUCK_IDLE,       // Nothing plucked lately.
    PLUCK_LISTENING,  // A pluck began: not enough yet.
    PLUCK_STEADY,     // Its note, while it sounds.
    PLUCK_HELD,       // The last one's note, after it.
    PLUCK_UNCLEAR,    // It ended, or goes on, with no note to trust.
} PluckState;

// The last readings, over 440 Hz.
typedef struct {
    float cents[PLUCK_READINGS], clarity[PLUCK_READINGS];
    bool overtones[PLUCK_READINGS];
    int count, next;
} PluckReadings;

typedef struct {
    float floor_db;      // The quiet there is between plucks.
    float levels[4], highs[4];  // The last levels, and those over the notes' range.
    bool loud;
    int since_onset;     // Hops since a sound began; -1 before the first.
    int since_loud;      // Hops since it was last loud.
    float loudest_db;    // How far over the quiet it got,
    PluckState before;   // and what was said before it began.
    // The note.
    bool locked;
    float peak_db;       // The loudest since its attack.
    float shown;         // Cents over 440 Hz, as it shows.
    PluckReadings kept;  // Its readings.
    int since_kept;      // Hops since one of them.
    bool fresh;          // It was found with no other note sounding before;
    float previous;      // else that one, over 440 Hz.
    float high_peak_db;  // The most over the notes' range at its attack.
    bool released;       // After a second of quiet: the note's string isn't heard any more.
    bool attacked;       // Plucked again: it may be another note,
    int since_attack;    // for a while. Alert: it made the same note again,
    bool alert;          // but another is still to be taken easily (two strings sound).
    float attack_high_db;  // The most over the notes' range since then.
    PluckReadings other; // Readings that aren't the note's: another one, if they insist.
    // What it says.
    PluckState state;
    float hz;            // The note's; 0 if none.
    float spread;        // Cents its readings are apart, at most, to each side.
    bool by_overtones;   // Most readings were.
} Pluck;

void pluckReset(Pluck *p);
// One hop: the level of its samples (dB, 0 is full), their level over the
// notes' range (an attack has it, a string that's let through again hardly),
// and the pitch of the window that ends with it.
void pluckFeed(Pluck *p, float level_db, float high_db, const Pitch *pitch);
// False if a hop this loud needs no pitch read: nothing sounds (pass one without a tone).
bool pluckNeedsPitch(const Pluck *p, float level_db);
// The level of count samples in dB; -120 for silence.
float pluckLevel(const float *samples, int count);
