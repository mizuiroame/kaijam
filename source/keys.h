// SPDX-License-Identifier: MIT
// The Piano's keys and the Pads, where they are and which note each is, and
// the fingers on them: a finger that comes down on one plays it, one that
// slides to another key plays that one, one that lifts lets it go. Pure: the
// live input's thread feeds it every few milliseconds, and the screen draws
// the same keys.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "livetap.h"

#define KEYS_WHITE 15       // Two octaves and the next C.
#define KEYS_BLACK_DEPTH 60 // Percent of the keys' height the black ones take.
#define KEYS_PADS 16
#define KEYS_PAD_COLUMNS 4
#define KEYS_OCTAVE_MIN 1   // The first key's octave: C1 (24)
#define KEYS_OCTAVE_MAX 6   // to C6 (84).
#define KEYS_EVENTS (2 * LIVE_FINGERS)
#define KEYS_VELOCITY 100   // A touch has no strength: all play the same.

typedef enum {
    KEYS_NONE,
    KEYS_PIANO,
    KEYS_DRUMS,
} KeysKind;

typedef struct {
    KeysKind kind;
    int x, y, w, h;  // Layout pixels, 0 to 4095.
    int octave;      // The Piano's first C.
} KeysLayout;

// A note played or let go.
typedef struct {
    uint8_t note;
    bool on;
} KeysEvent;

typedef struct {
    uint32_t id[LIVE_FINGERS];  // The fingers down,
    int note[LIVE_FINGERS];     // the note each plays (-1: none),
    int count;
    uint64_t layout;  // on the keys as they were (packed).
} KeysTracker;

// The note under x, y, or -1. Black keys first, in their part of the height.
int keysNoteAt(const KeysLayout *k, int x, int y);
// The first and the last note of the layout (the Pads: their GM drums, in order).
int keysFirstNote(const KeysLayout *k);
int keysNoteCount(const KeysLayout *k);
// The n-th key or pad, left to right (the Pads: rows from the top).
int keysNote(const KeysLayout *k, int n);
bool keysIsBlack(int note);
// Where a note's key or pad is drawn. False if it isn't on the layout.
bool keysRect(const KeysLayout *k, int note, int *x, int *y, int *w, int *h);

// What the fingers did since last time: up to KEYS_EVENTS events, offs first.
// A note goes off when no finger holds it. If the layout changed, all go off.
int keysUpdate(KeysTracker *t, const KeysLayout *k, const LiveFinger *fingers, int count, KeysEvent *out);
// The notes held now, as bits (note 0 to 127 in two words).
void keysHeld(const KeysTracker *t, uint64_t held[2]);

uint64_t keysPack(const KeysLayout *k);
void keysUnpack(uint64_t packed, KeysLayout *k);
