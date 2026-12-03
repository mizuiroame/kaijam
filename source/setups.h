// SPDX-License-Identifier: MIT
// Saved setups: the metronome's tempo, bar, accents and subdivision with a
// name, in the order chosen (a set list). Kept in setups.txt in KaiJam's
// folder, one "setup=name|bpm|beats|unit|subdivision|accents|cross|dotted" a
// line (older ones have no cross, or no dotted: 0). Pure.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config.h"

#define SETUPS_MAX 24
#define SETUP_NAME_MAX 32  // Bytes, as the console's keyboard is asked for.

typedef struct {
    char name[SETUP_NAME_MAX + 1];
    int bpm, beats, unit, subdivision;
    int cross;  // A polyrhythm, or 0; an optional field in the file.
    int dotted; // 1: a compound bar counts dotted notes (practice.h); optional, the last.
    uint8_t accents[METER_BEATS_MAX];
} Setup;

typedef struct {
    Setup items[SETUPS_MAX];
    int count;
} SetupList;

Setup setupFromConfig(const Config *c);
// Into the settings: the tempo, the bar, its accents and the subdivision.
void setupApply(const Setup *s, Config *c);
// Line breaks and | become spaces; cut to SETUP_NAME_MAX on a whole character; never empty.
void setupSetName(Setup *s, const char *name);
// "♪ = 96  ·  7/8", the note drawn (noteglyph.h).
void setupSummary(const Setup *s, char *out, size_t size);

// False if the list is full.
bool setupsAdd(SetupList *list, Setup s);
void setupsRemove(SetupList *list, int index);
// One place up (-1) or down (1), if there's one.
void setupsMove(SetupList *list, int index, int delta);
// A missing or bad file: what could be read (nothing, if missing).
void setupsLoad(SetupList *list, const char *folder);
bool setupsSave(const SetupList *list, const char *folder);
