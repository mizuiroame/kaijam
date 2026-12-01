// SPDX-License-Identifier: MIT
// Colors, layout and small controls shared by the views.
#pragma once

#include <stdbool.h>

#include "font.h"
#include "gfx.h"
#include "ui_hit.h"

#define COLOR_BG GFX_RGB(0x12, 0x12, 0x14)
#define COLOR_SURFACE GFX_RGB(0x1C, 0x1C, 0x21)
#define COLOR_SURFACE_HI GFX_RGB(0x2C, 0x2C, 0x34)
// The accent color chosen in Settings; set at the start of each frame by uiDraw.
extern Color g_accent;
#define COLOR_ACCENT g_accent
#define COLOR_TEXT GFX_RGB(0xF2, 0xF2, 0xF5)
#define COLOR_DIM GFX_RGB(0xA4, 0xA4, 0xB0)
#define COLOR_FAINT GFX_RGB(0x5E, 0x5E, 0x6A)
#define COLOR_ERROR GFX_RGB(0xFF, 0x8A, 0x5C)
#define COLOR_GOOD GFX_RGB(0x5B, 0xD6, 0x7A)
#define COLOR_LIVE GFX_RGB(0xFF, 0x52, 0x6B)

#define MARGIN 32
#define HEADER_H 64
#define FOOTER_Y 664
#define STEPPER_H 56

// The ring around the control that left and right change.
void uiFocusRing(int x, int y, int w, int h, int radius);
// A round button with a sign: "+10", or "<" and ">" for arrows.
void uiRoundButton(float cx, float cy, int r, const char *sign, HitKind kind, int arg);
// A big button with its key's badge before the label; filled if strong.
void uiBigButton(int x, int y, int w, int h, const char *key, const char *label, bool strong, HitKind kind, int arg);
// A choice: its label, and its value between arrows; a tap on either half
// steps it back or forward (args -step and step). keys: badges before the
// label ("X", "L R"), or "". focused: with the ring.
void uiStepper(bool focused, int x, int y, int w, const char *keys, const char *label, const char *value, HitKind kind, int step);
// A row of buttons: one of count, with its label; picked is highlighted.
void uiChip(int x, int y, int w, int h, const char *label, bool picked, HitKind kind, int arg);
// Text centered on cx, cut to max_w.
void uiCenteredClipped(FontFace face, int px, int cx, int y, int max_w, const char *text, Color color);
