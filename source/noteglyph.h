// SPDX-License-Identifier: MIT
// Small pictures of notes (whole, half, quarter, eighth, sixteenth, and each
// dotted) drawn as glyphs of the font: a text may hold them as characters of
// Unicode's private use area, so "♩ = 120" is measured, centered and cut as
// any text, whatever fonts the console has. Pure: makes the bitmaps.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NOTE_GLYPH_FIRST 0xE000u  // + 0 whole, 1 half, 2 quarter, 3 eighth, 4 sixteenth;
#define NOTE_GLYPH_DOTTED 5       // + 5 the same dotted.
#define NOTE_GLYPH_COUNT 10

typedef struct {
    uint8_t *bitmap;  // w x h coverage, malloc'd (free it); NULL if w or h is 0.
    int w, h;
    int xoff, yoff;   // From the pen to the bitmap's top left (yoff from the baseline, up negative).
    float advance;
} NoteGlyph;

bool noteGlyphIs(uint32_t cp);
// The glyph for cp at a font size of px pixels. False if cp isn't one, or out of memory.
bool noteGlyphMake(uint32_t cp, int px, NoteGlyph *out);
// The character for a time signature's note (1, 2, 4, 8, 16; others are 4),
// dotted or not, as UTF-8 (3 bytes and a 0) into out.
void noteGlyphText(int unit, bool dotted, char out[4]);
