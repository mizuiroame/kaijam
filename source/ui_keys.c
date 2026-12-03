// SPDX-License-Identifier: MIT
// The Piano and the Pads tabs: their choices on top, and the keys or pads
// below, lit while they sound.
#include <stdio.h>

#include "gm.h"
#include "lang.h"
#include "tuning.h"
#include "ui.h"
#include "ui_common.h"

#define CHOICES_Y 88
#define CHOICE_GAP 16
#define PAD_GAP 10
#define WHITE_KEY GFX_RGB(0xE8, 0xE8, 0xEE)
#define BLACK_KEY GFX_RGB(0x24, 0x24, 0x2A)
#define PICKED_LINE 5

static bool sounding(const uint64_t held[2], int note)
{
    return note >= 0 && note < 128 && (held[note >> 6] >> (note & 63) & 1u);
}

// The key the buttons play: an outline in the accent, over the keys around it.
static void drawPicked(const KeysLayout *k, int note)
{
    int x, y, w, h, t = PICKED_LINE;
    if (note < 0 || !keysRect(k, note, &x, &y, &w, &h))
        return;
    gfxFillRect(x, y, w, t, COLOR_ACCENT);
    gfxFillRect(x, y + h - t, w, t, COLOR_ACCENT);
    gfxFillRect(x, y, t, h, COLOR_ACCENT);
    gfxFillRect(x + w - t, y, t, h, COLOR_ACCENT);
}

static void drawKey(const KeysLayout *k, int note, bool lit, int names)
{
    int x, y, w, h;
    if (!keysRect(k, note, &x, &y, &w, &h))
        return;
    bool black = keysIsBlack(note);
    if (black)
        gfxFillRoundRect(x, y, w, h, 6, lit ? COLOR_ACCENT : BLACK_KEY);
    else
        gfxFillRoundRect(x + 2, y, w - 4, h, 8, lit ? COLOR_ACCENT : WHITE_KEY);
    if (!black && note % 12 == 0) {  // Each C says which it is.
        char name[16];
        tuningNoteName(note, names, true, name, sizeof(name));
        fontDrawCentered(FONT_BOLD, 18, (float)x + w / 2.0f, (float)(y + h - 24), name, lit ? COLOR_BG : COLOR_FAINT);
    }
    uiHitAdd(x, y, w, h, HIT_KEY, note);
}

static void drawPianoChoices(const App *app)
{
    char octave[48], low[16], high[16];
    KeysLayout k = appKeysLayout(app);
    tuningNoteName(keysFirstNote(&k), app->config.note_names, true, low, sizeof(low));
    tuningNoteName(keysFirstNote(&k) + keysNoteCount(&k) - 1, app->config.note_names, true, high, sizeof(high));
    snprintf(octave, sizeof(octave), "%s - %s", low, high);
    int w = (GFX_WIDTH - 2 * MARGIN - 2 * CHOICE_GAP) / 3, x = MARGIN;
    uiStepper(app->piano_focus == PIANO_SOUND, x, CHOICES_Y, w, "X", T("Sound"),
              T(gmSoundName(app->config.piano_sound)), HIT_PIANO_SOUND, 1);
    x += w + CHOICE_GAP;
    uiStepper(app->piano_focus == PIANO_OCTAVE, x, CHOICES_Y, w, "L R", T("Keys"), octave, HIT_PIANO_OCTAVE, 1);
    x += w + CHOICE_GAP;
    uiStepper(app->piano_focus == PIANO_SUSTAIN, x, CHOICES_Y, w, "Y", T("Sustain"),
              app->config.piano_sustain ? T("On") : T("Off"), HIT_PIANO_SUSTAIN, 1);
}

void uiDrawPiano(const App *app)
{
    drawPianoChoices(app);
    KeysLayout k = appKeysLayout(app);
    if (k.kind != KEYS_PIANO)
        return;  // A panel is open: drawn as it was, without its keys.
    uint64_t held[2];
    appKeysSounding(app, held);
    int count = keysNoteCount(&k), picked = app->piano_focus == PIANO_KEYS ? keysNote(&k, app->piano_cursor) : -1;
    for (int pass = 0; pass < 2; pass++)  // White keys, then the black ones over them.
        for (int i = 0; i < count; i++) {
            int note = keysNote(&k, i);
            if (keysIsBlack(note) == (pass == 1))
                drawKey(&k, note, sounding(held, note), app->config.note_names);
        }
    drawPicked(&k, picked);
}

static const char *drumName(int note)
{
    switch (note) {
    case 49: return N_("Crash");
    case 51: return N_("Ride");
    case 42: return N_("Hi-hat");
    case 46: return N_("Open hi-hat");
    case 50: return N_("High tom");
    case 47: return N_("Middle tom");
    case 45: return N_("Low tom");
    case 56: return N_("Cowbell");
    case 38: return N_("Snare");
    case 37: return N_("Rim");
    case 39: return N_("Clap");
    case 54: return N_("Tambourine");
    case 36: return N_("Kick");
    case 62: return N_("High conga");
    case 64: return N_("Low conga");
    default: return N_("Maracas");
    }
}

void uiDrawPads(const App *app)
{
    KeysLayout k = appKeysLayout(app);
    int x = (GFX_WIDTH - 760) / 2;
    uiStepper(app->pads_focus == PADS_KIT, x, CHOICES_Y, 760, "X", T("Kit"),
              app->config.pads_kit ? T("Electronic") : T("Acoustic"), HIT_PADS_KIT, 1);
    if (k.kind != KEYS_DRUMS)
        return;
    uint64_t held[2];
    appKeysSounding(app, held);
    for (int i = 0; i < KEYS_PADS; i++) {
        int note = keysNote(&k, i), px, py, pw, ph;
        keysRect(&k, note, &px, &py, &pw, &ph);
        px += PAD_GAP / 2, py += PAD_GAP / 2, pw -= PAD_GAP, ph -= PAD_GAP;
        bool lit = sounding(held, note);
        if (app->pads_focus == PADS_PADS && i == app->pads_cursor)
            uiFocusRing(px, py, pw, ph, 14);  // Under the pad: its edge shows round it.
        gfxFillRoundRect(px, py, pw, ph, 14, lit ? COLOR_ACCENT : COLOR_SURFACE_HI);
        uiCenteredClipped(FONT_BOLD, 20, px + pw / 2, py + ph / 2 - 12, pw - 16, T(drumName(note)),
                          lit ? COLOR_BG : COLOR_TEXT);
        uiHitAdd(px, py, pw, ph, HIT_KEY, note);
    }
}
