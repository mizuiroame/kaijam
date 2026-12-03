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

// Compound bars: 6/8, 9/8, 12/8 (any beats that divide by 3, over 8 or 16)
// can count the tempo in dotted notes, as most of their music is felt: 6/8
// at "♩. = 60" plays 2 pulses a bar, the bar's eighths as their subdivision,
// accented as the bar's 1st and 4th notes are. The tempo is then the pulses';
// the trainer, the taps and the light go by them.
bool practiceCompound(const Config *c);
// Dotted counting is chosen and the bar is compound.
bool practiceDotted(const Config *c);
// The beats the metronome plays (and the screen shows): the pulses, if dotted.
int practicePulses(const Config *c);
// The bar's note that beat (as the metronome plays it) is: 3 times it if dotted.
int practiceWrittenBeat(const Config *c, int beat);
// The subdivision played: if dotted, 1 or 3 (the bar's notes).
int practiceSubdivision(const Config *c);
// The bar as the metronome gets it.
MetroBar practiceBar(const Config *c);
// The tempo with the note it counts, drawn: "♩ = 120", "♩. = 60" (noteglyph.h).
void practiceTempoText(const Config *c, int bpm, char *out, size_t size);
// Dotted counting on or off, the music kept at its speed (the tempo times or over 3). False if not compound.
bool practiceToggleDotted(Config *c);

// The polyrhythm played: the config's, if it fits the bar's beats, else 0.
int practiceCross(const Config *c);
// The Subdivision control: Beats only, In 2, 3 and 4, then the polyrhythms
// that fit the bar (3:2, 5:2...), around; choosing one sets or clears cross.
void practiceStepSubdivision(Config *c, int delta);
// "In 2", or "Polyrhythm 3:2".
void practiceSubdivisionName(const Config *c, char *out, size_t size);
