// SPDX-License-Identifier: MIT
#include "noteglyph.h"

#include <math.h>
#include <stdlib.h>

#define SAMPLES 4            // Per pixel side: 16 samples a pixel.
#define SIZE 1.25f           // Of the font's size: a note reads as big as a capital.
#define HEAD_A 0.165f        // The head's half width and half height,
#define HEAD_B 0.115f        // in font pixels,
#define HEAD_TILT (-0.35f)   // and its slant (radians).
#define HEAD_X 0.17f         // Its middle, from the pen,
#define HEAD_Y (-0.11f)      // and from the baseline.
#define STEM_W 0.036f
#define STEM_H 0.70f
#define FLAG_W 0.045f
#define FLAG_GAP 0.17f
#define DOT_R 0.042f
#define TOP (-0.86f)         // The bitmap's top and bottom, from the baseline.
#define BOTTOM 0.04f

typedef struct {
    int kind;  // 0 whole ... 4 sixteenth.
    bool dotted;
} Shape;

static float stemX(void)
{
    return HEAD_X + HEAD_A * 0.92f - STEM_W;
}

// Whether (x, y) is inside an ellipse of half axes a, b about (cx, cy), slanted.
static bool inEllipse(float x, float y, float cx, float cy, float a, float b, float tilt)
{
    float dx = x - cx, dy = y - cy, c = cosf(tilt), s = sinf(tilt);
    float u = dx * c + dy * s, v = -dx * s + dy * c;
    return (u * u) / (a * a) + (v * v) / (b * b) <= 1.0f;
}

static float segmentDistance(float x, float y, float x0, float y0, float x1, float y1)
{
    float vx = x1 - x0, vy = y1 - y0, t = ((x - x0) * vx + (y - y0) * vy) / (vx * vx + vy * vy);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    float dx = x - (x0 + t * vx), dy = y - (y0 + t * vy);
    return sqrtf(dx * dx + dy * dy);
}

static bool inHead(const Shape *s, float x, float y)
{
    float a = s->kind == 0 ? HEAD_A * 1.15f : HEAD_A, tilt = s->kind == 0 ? 0.0f : HEAD_TILT;
    if (!inEllipse(x, y, HEAD_X, HEAD_Y, a, HEAD_B, tilt))
        return false;
    if (s->kind >= 2)
        return true;
    // Whole and half notes are open: a hole slanted the other way.
    return !inEllipse(x, y, HEAD_X, HEAD_Y, a * 0.62f, HEAD_B * 0.48f, s->kind == 0 ? 0.9f : -0.9f);
}

static bool inFlags(const Shape *s, float x, float y)
{
    float sx = stemX() + STEM_W, top = HEAD_Y - STEM_H;
    for (int f = 0; f < s->kind - 2; f++) {
        float y0 = top + f * FLAG_GAP;
        if (segmentDistance(x, y, sx, y0, sx + 0.12f, y0 + 0.16f) <= FLAG_W / 2 ||
            segmentDistance(x, y, sx + 0.12f, y0 + 0.16f, sx + 0.14f, y0 + 0.34f) <= FLAG_W / 2)
            return true;
    }
    return false;
}

static float dotX(const Shape *s)
{
    return s->kind >= 3 ? stemX() + STEM_W + 0.22f : HEAD_X + HEAD_A + 0.10f;
}

static bool inside(const Shape *s, float x, float y)
{
    if (inHead(s, x, y))
        return true;
    if (s->kind >= 1 && x >= stemX() && x <= stemX() + STEM_W && y >= HEAD_Y - STEM_H && y <= HEAD_Y)
        return true;
    if (s->kind >= 3 && inFlags(s, x, y))
        return true;
    float dx = x - dotX(s), dy = y - (HEAD_Y - 0.02f);
    return s->dotted && dx * dx + dy * dy <= DOT_R * DOT_R;
}

static float advanceOf(const Shape *s)
{
    float right = s->kind >= 3 ? stemX() + STEM_W + 0.16f : s->kind == 0 ? HEAD_X + HEAD_A * 1.15f : HEAD_X + HEAD_A;
    if (s->dotted)
        right = dotX(s) + DOT_R;
    return right + 0.08f;
}

bool noteGlyphIs(uint32_t cp)
{
    return cp >= NOTE_GLYPH_FIRST && cp < NOTE_GLYPH_FIRST + NOTE_GLYPH_COUNT;
}

bool noteGlyphMake(uint32_t cp, int px, NoteGlyph *out)
{
    if (!noteGlyphIs(cp) || px <= 0)
        return false;
    int index = (int)(cp - NOTE_GLYPH_FIRST);
    Shape s = {index % NOTE_GLYPH_DOTTED, index >= NOTE_GLYPH_DOTTED};
    float scale = (float)px * SIZE;
    *out = (NoteGlyph){.advance = advanceOf(&s) * scale};
    out->xoff = 0;
    out->yoff = (int)floorf(TOP * scale);
    out->w = (int)ceilf(out->advance);
    out->h = (int)ceilf(BOTTOM * scale) - out->yoff;
    out->bitmap = calloc((size_t)out->w * (size_t)out->h, 1);
    if (!out->bitmap)
        return false;
    for (int row = 0; row < out->h; row++)
        for (int col = 0; col < out->w; col++) {
            int hits = 0;
            for (int sy = 0; sy < SAMPLES; sy++)
                for (int sx = 0; sx < SAMPLES; sx++) {
                    float x = (col + (sx + 0.5f) / SAMPLES) / scale;
                    float y = (out->yoff + row + (sy + 0.5f) / SAMPLES) / scale;
                    hits += inside(&s, x, y);
                }
            out->bitmap[row * out->w + col] = (uint8_t)(hits * 255 / (SAMPLES * SAMPLES));
        }
    return true;
}

void noteGlyphText(int unit, bool dotted, char out[4])
{
    int kind = unit == 1 ? 0 : unit == 2 ? 1 : unit == 8 ? 3 : unit == 16 ? 4 : 2;
    uint32_t cp = NOTE_GLYPH_FIRST + (uint32_t)kind + (dotted ? NOTE_GLYPH_DOTTED : 0);
    out[0] = (char)(0xE0 | (cp >> 12));
    out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[2] = (char)(0x80 | (cp & 0x3F));
    out[3] = '\0';
}
