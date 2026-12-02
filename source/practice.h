// SPDX-License-Identifier: MIT
// Practice on the metronome, as the settings keep it: the speed trainer,
// silent bars, the count-in, and polyrhythms in the Subdivision control.
// The Metronome tab's Practice control turns it on and off; the Settings
// page Practice changes how it goes. Pure: no engine, no drawing.
#pragma once

#include <stddef.h>

#include "config.h"
#include "metronome.h"
#include "settings.h"

#define PRACTICE_TO_STEP 5     // Up to: beats per minute a press.

typedef enum {
    PRACTICE_OFF,
    PRACTICE_TRAINER,
    PRACTICE_MUTED,
    PRACTICE_BOTH,
    PRACTICE_MODES,
} PracticeMode;

PracticeMode practiceMode(const Config *c);
// The Practice control: the next mode, or the one before, around.
void practiceStepMode(Config *c, int delta);
const char *practiceModeName(int mode);
// What the metronome gets: the trainer's to, and mute, are 0 when off.
MetroPractice practiceOf(const Config *c);
// A row of the Practice page, left (-1) or right (1).
void practiceChange(Config *c, SettingRow row, int delta);
// The row's value as shown; "" for a row that isn't the page's.
void practiceValue(const Config *c, SettingRow row, char *out, size_t size);

// The polyrhythm played: the config's, if it fits the bar's beats, else 0.
int practiceCross(const Config *c);
// The Subdivision control: Beats only, In 2, 3 and 4, then the polyrhythms
// that fit the bar (3:2, 5:2...), around; choosing one sets or clears cross.
void practiceStepSubdivision(Config *c, int delta);
// "In 2", or "Polyrhythm 3:2".
void practiceSubdivisionName(const Config *c, char *out, size_t size);
