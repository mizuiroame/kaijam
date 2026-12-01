// SPDX-License-Identifier: MIT
// The Tones tab: the wheel of notes, and the choices beside it.
#include <math.h>
#include <stdio.h>

#include "lang.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"

#define WHEEL_X 330
#define WHEEL_Y 362
#define WHEEL_R 236
#define NOTE_R 44
#define PLAY_R 150
#define COLUMN_X 680
#define COLUMN_W (GFX_WIDTH - MARGIN - COLUMN_X)
#define ROW_STEP (STEPPER_H + 10)
#define COLUMN_Y 88
#define STRING_H 64
#define STRING_GAP 8
#define HINT_LINE 26

static void drawWheel(const App *app)
{
    char name[16];
    int picked = app->config.tone_note % 12;
    for (int i = 0; i < 12; i++) {
        double a = 2 * M_PI * i / 12 - M_PI / 2;
        float x = WHEEL_X + (float)(WHEEL_R * cos(a)), y = WHEEL_Y + (float)(WHEEL_R * sin(a));
        bool on = i == picked;
        gfxFillCircle((int)x, (int)y, NOTE_R, on ? COLOR_ACCENT : COLOR_SURFACE_HI);
        tuningNoteName(i, app->config.note_names, false, name, sizeof(name));
        fontDrawCentered(FONT_BOLD, 24, x, y, name, on ? COLOR_BG : COLOR_TEXT);
        uiHitAdd((int)x - NOTE_R, (int)y - NOTE_R, 2 * NOTE_R, 2 * NOTE_R, HIT_NOTE, i);
    }
}

// In the wheel's middle: the note, its frequency, and play or stop.
static void drawPlay(const App *app)
{
    const Config *c = &app->config;
    char text[32];
    float x = WHEEL_X, y = WHEEL_Y;
    if (app->tone_on)
        gfxFillCircle(WHEEL_X, WHEEL_Y, PLAY_R + 6, COLOR_ACCENT);
    gfxFillCircle(WHEEL_X, WHEEL_Y, PLAY_R, COLOR_SURFACE);
    tuningNoteName(c->tone_note, c->note_names, true, text, sizeof(text));
    fontDrawCentered(FONT_BOLD, 64, x, y - 46, text, COLOR_TEXT);
    snprintf(text, sizeof(text), "%.2f Hz", tuningHz(c->tone_note, c->a4, c->calibration));
    fontDrawCentered(FONT_REGULAR, 22, x, y + 14, text, COLOR_DIM);
    if (app->tone_on)
        gfxFillRoundRect(WHEEL_X - 18, WHEEL_Y + 54, 36, 36, 5, COLOR_ACCENT);
    else
        gfxTriangle(x - 16, y + 50, x - 16, y + 94, x + 24, y + 72, COLOR_ACCENT);
    uiDrawButton(WHEEL_X - 62, y + 72, "A", COLOR_SURFACE_HI, COLOR_TEXT);
    uiHitAdd(WHEEL_X - 105, WHEEL_Y - 105, 210, 210, HIT_TONE_PLAY, 0);
}

static const char *soundName(int sound)
{
    static const char *const NAMES[TONE_SOUND_COUNT] = {N_("Automatic"), N_("Pure"), N_("Soft (triangle)"),
                                                         N_("Full (harmonics)"), N_("Tuning fork")};
    return sound >= 0 && sound < TONE_SOUND_COUNT ? T(NAMES[sound]) : "";
}

static int drawStrings(const App *app, int y)
{
    Tuning t = appTuning(app);
    if (t.count == 0)
        return y;
    int w = (COLUMN_W - (t.count - 1) * STRING_GAP) / t.count, picked = appToneString(app);
    char name[16];
    for (int i = 0; i < t.count; i++) {
        tuningNoteName(t.notes[i], app->config.note_names, true, name, sizeof(name));
        uiChip(COLUMN_X + i * (w + STRING_GAP), y, w, STRING_H, name, i == picked, HIT_STRING, i);
    }
    return y + STRING_H + 10;
}

static void drawHints(const App *app, int y)
{
    if (appToneHardlyHeard(app)) {
        fontDrawClipped(FONT_REGULAR, 18, COLUMN_X, y, COLUMN_W,
                        T("The console's speaker hardly gives a note this low with this sound:"), COLOR_ERROR);
        fontDrawClipped(FONT_REGULAR, 18, COLUMN_X, y + HINT_LINE, COLUMN_W,
                        T("choose Automatic or Full, or use headphones."), COLOR_ERROR);
        return;
    }
    if (app->config.tone_sound == TONE_AUTO && appToneWaveNow(app) == WAVE_FULL) {
        fontDrawClipped(FONT_REGULAR, 18, COLUMN_X, y, COLUMN_W,
                        T("A low note: Automatic adds harmonics, so a small speaker gives its pitch."), COLOR_DIM);
        return;
    }
    fontDrawClipped(FONT_REGULAR, 18, COLUMN_X, y, COLUMN_W, T("Play it beside your instrument: as they get closer,"), COLOR_DIM);
    fontDrawClipped(FONT_REGULAR, 18, COLUMN_X, y + HINT_LINE, COLUMN_W, T("the beating slows, and stops when they match."), COLOR_DIM);
}

void uiDrawTones(const App *app)
{
    const Config *c = &app->config;
    char text[48];
    drawWheel(app);
    drawPlay(app);
    int y = COLUMN_Y;
    uiStepper(COLUMN_X, y, COLUMN_W, "X", T("Instrument"), instrumentName(c->instrument), HIT_INSTRUMENT, 1);
    y = drawStrings(app, y + ROW_STEP);
    if (c->instrument == INSTRUMENT_CUSTOM && appToneString(app) >= 0) {  // Left and right change its note.
        tuningNoteName(c->tone_note, c->note_names, true, text, sizeof(text));
        uiStepper(COLUMN_X, y, COLUMN_W, "<>", T("This string's note"), text, HIT_CUSTOM_NOTE, 1);
    } else {
        snprintf(text, sizeof(text), "%d", c->tone_note / 12 - 1);
        uiStepper(COLUMN_X, y, COLUMN_W, "<>", T("Octave"), text, HIT_OCTAVE, 1);
    }
    uiStepper(COLUMN_X, y + ROW_STEP, COLUMN_W, "Y", T("Sound"), soundName(c->tone_sound), HIT_WAVE, 1);
    snprintf(text, sizeof(text), "%d Hz", c->a4);
    uiStepper(COLUMN_X, y + 2 * ROW_STEP, COLUMN_W, "L R", T("A4"), text, HIT_A4, 1);
    drawHints(app, y + 3 * ROW_STEP + 8);
}
