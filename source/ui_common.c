// SPDX-License-Identifier: MIT
#include "ui_common.h"

#include <stdio.h>
#include <string.h>

#include "ui_buttons.h"

#define STEPPER_PAD 16
#define STEPPER_LABEL 18
#define STEPPER_VALUE 21
#define RING 3
#define ARROW_W 10
#define ARROW_H 16
#define ARROW_SPACE 34

Color g_accent = GFX_RGB(0xA7, 0x8B, 0xFA);

void uiFocusRing(int x, int y, int w, int h, int radius)
{
    gfxFillRoundRect(x - RING, y - RING, w + 2 * RING, h + 2 * RING, radius + RING, COLOR_TEXT);
    gfxFillRoundRect(x, y, w, h, radius, COLOR_SURFACE);
}

void uiRoundButton(float cx, float cy, int r, const char *sign, HitKind kind, int arg)
{
    gfxFillCircle((int)cx, (int)cy, r, COLOR_SURFACE_HI);
    if (sign[0] == '<')
        gfxFillTriangleLeft((int)cx - 10, (int)cy - 14, 18, 28, COLOR_TEXT);
    else if (sign[0] == '>')
        gfxFillTriangleRight((int)cx - 8, (int)cy - 14, 18, 28, COLOR_TEXT);
    else
        fontDrawCentered(FONT_BOLD, r * 2 / 3, cx, cy, sign, COLOR_TEXT);
    uiHitAdd((int)cx - r - 4, (int)cy - r - 4, 2 * r + 8, 2 * r + 8, kind, arg);
}

// Text from x with its middle at cy, cut to max_w if it doesn't fit.
static void middleClipped(FontFace face, int px, int x, float cy, int max_w, const char *text, Color color)
{
    if (fontTextWidth(face, px, text) <= max_w)
        fontDrawMiddle(face, px, x, cy, text, color);
    else
        fontDrawClipped(face, px, x, (int)cy - px * 2 / 3, max_w, text, color);
}

void uiBigButton(int x, int y, int w, int h, const char *key, const char *label, bool strong, HitKind kind, int arg)
{
    Color bg = strong ? COLOR_ACCENT : COLOR_SURFACE_HI, fg = strong ? COLOR_BG : COLOR_TEXT;
    gfxFillRoundRect(x, y, w, h, h / 2, bg);
    int key_w = key[0] ? uiButtonWidth(key) + 12 : 0, text_w = fontTextWidth(FONT_BOLD, 22, label);
    int most = w - 2 * 20 - key_w;
    text_w = text_w > most ? most : text_w;
    int at = x + (w - key_w - text_w) / 2;
    float cy = (float)y + (float)h / 2.0f;
    if (key[0])
        uiDrawButton(at, cy, key, strong ? COLOR_BG : COLOR_SURFACE, COLOR_TEXT);
    middleClipped(FONT_BOLD, 22, at + key_w, cy, text_w + 1, label, fg);
    uiHitAdd(x, y, w, h, kind, arg);
}

// The badges of keys ("L R"), from x. Returns the width used, with the space after them.
static int drawKeys(const char *keys, int x, float cy)
{
    int used = 0;
    char key[8];
    for (const char *p = keys; *p;) {
        size_t n = strcspn(p, " ");
        snprintf(key, sizeof(key), "%.*s", (int)(n < sizeof(key) ? n : sizeof(key) - 1), p);
        uiDrawButton(x + used, cy, key, COLOR_SURFACE_HI, COLOR_DIM);
        used += uiButtonWidth(key) + 4;
        p += n + (p[n] == ' ');
    }
    return used ? used + 8 : 0;
}

void uiStepper(bool focused, int x, int y, int w, const char *keys, const char *label, const char *value, HitKind kind,
               int step)
{
    float cy = (float)y + STEPPER_H / 2.0f;
    int right = x + w - STEPPER_PAD, left = x + STEPPER_PAD;
    gfxFillRoundRect(x, y, w, STEPPER_H, 12, COLOR_SURFACE);
    if (focused)
        uiFocusRing(x, y, w, STEPPER_H, 12);
    left += drawKeys(keys, left, cy);
    int value_w = fontTextWidth(FONT_BOLD, STEPPER_VALUE, value), most = w / 2 - ARROW_SPACE;
    value_w = value_w > most ? most : value_w;
    int value_x = right - ARROW_SPACE - value_w, middle = value_x + value_w / 2;
    middleClipped(FONT_REGULAR, STEPPER_LABEL, left, cy, value_x - ARROW_SPACE - left, label, COLOR_DIM);
    middleClipped(FONT_BOLD, STEPPER_VALUE, value_x, cy, value_w + 1, value, COLOR_ACCENT);
    gfxFillTriangleLeft(value_x - ARROW_SPACE + 6, (int)cy - ARROW_H / 2, ARROW_W, ARROW_H, COLOR_DIM);
    gfxFillTriangleRight(right - ARROW_W, (int)cy - ARROW_H / 2, ARROW_W, ARROW_H, COLOR_DIM);
    uiHitAdd(x, y, middle - x, STEPPER_H, kind, -step);
    uiHitAdd(middle, y, x + w - middle, STEPPER_H, kind, step);
}

void uiChip(int x, int y, int w, int h, const char *label, bool picked, HitKind kind, int arg)
{
    gfxFillRoundRect(x, y, w, h, 12, picked ? COLOR_ACCENT : COLOR_SURFACE_HI);
    int text_w = fontTextWidth(FONT_BOLD, 22, label);
    text_w = text_w > w - 8 ? w - 8 : text_w;
    middleClipped(FONT_BOLD, 22, x + (w - text_w) / 2, (float)y + (float)h / 2.0f, text_w + 1, label,
                  picked ? COLOR_BG : COLOR_TEXT);
    uiHitAdd(x, y, w, h, kind, arg);
}

void uiCenteredClipped(FontFace face, int px, int cx, int y, int max_w, const char *text, Color color)
{
    int w = fontTextWidth(face, px, text);
    w = w > max_w ? max_w : w;
    fontDrawClipped(face, px, cx - w / 2, y, w + 1, text, color);
}
