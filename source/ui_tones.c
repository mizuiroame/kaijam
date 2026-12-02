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
    bool focused = app->tones_focus == TONES_NOTE;
    if (app->tone_on || focused)
        gfxFillCircle(WHEEL_X, WHEEL_Y, PLAY_R + (focused ? 3 : 6), focused ? COLOR_TEXT : COLOR_ACCENT);
    if (app->tone_on && focused)
        gfxFillCircle(WHEEL_X, WHEEL_Y, PLAY_R, COLOR_ACCENT);
    gfxFillCircle(WHEEL_X, WHEEL_Y, app->tone_on && focused ? PLAY_R - 6 : PLAY_R, COLOR_SURFACE);
    tuningNoteName(c->tone_note, c->note_names, true, text, sizeof(text));
    fontDrawCentered(FONT_BOLD, 64, x, y - 46, text, COLOR_TEXT);
    gfxFillTriangleLeft(WHEEL_X - 128, WHEEL_Y - 58, 14, 24, COLOR_DIM);
    gfxFillTriangleRight(WHEEL_X + 114, WHEEL_Y - 58, 14, 24, COLOR_DIM);
    snprintf(text, sizeof(text), "%.2f Hz", tuningHz(c->tone_note, c->a4, c->calibration));
    fontDrawCentered(FONT_REGULAR, 22, x, y + 14, text, COLOR_DIM);
    if (app->tone_on)
        gfxFillRoundRect(WHEEL_X - 18, WHEEL_Y + 54, 36, 36, 5, COLOR_ACCENT);
    else
        gfxTriangle(x - 16, y + 50, x - 16, y + 94, x + 24, y + 72, COLOR_ACCENT);
    uiDrawButton(WHEEL_X - 62, y + 72, "A", COLOR_SURFACE_HI, COLOR_TEXT);
    uiHitAdd(WHEEL_X - 105, WHEEL_Y - 20, 210, 125, HIT_TONE_PLAY, 0);
    uiHitAdd(WHEEL_X - 140, WHEEL_Y - 95, 140, 75, HIT_NOTE_STEP, -1);
    uiHitAdd(WHEEL_X, WHEEL_Y - 95, 140, 75, HIT_NOTE_STEP, 1);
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
    if (app->tones_focus == TONES_STRINGS)
        uiFocusRing(COLUMN_X - 4, y - 4, COLUMN_W + 8, STRING_H + 8, 14);
    for (int i = 0; i < t.count; i++) {
        tuningNoteName(t.notes[i], app->config.note_names, true, name, sizeof(name));
        uiChip(COLUMN_X + i * (w + STRING_GAP), y, w, STRING_H, name, i == picked, HIT_STRING, i);
    }
    return y + STRING_H + 10;
}

static void drawHints(const App *app, int y)
{
    const char *one = T("Play it beside your instrument: as they get closer,");
    const char *two = T("the beating slows, and stops when they match.");
    ToneReach reach = appToneReach(app);
    bool counting = app->tone_on && atomic_load_explicit(&app->engine->counting_in, memory_order_relaxed);
    if (counting) {
        one = T("Count-in: a bar of clicks,");
        two = T("and then the tone.");
    } else if (reach != REACH_HEARD) {
        one = reach == REACH_HARDLY ? T("The console's speaker hardly gives a note this low with this sound:")
                                    : T("The console's speaker may give this note faintly with this sound:");
        two = T("choose Automatic or Full, or use headphones.");
    }
    Color color = counting ? COLOR_ACCENT : reach == REACH_HARDLY ? COLOR_ERROR : COLOR_DIM;
    fontDrawClipped(FONT_REGULAR, 18, COLUMN_X, y, COLUMN_W, one, color);
    fontDrawClipped(FONT_REGULAR, 18, COLUMN_X, y + HINT_LINE, COLUMN_W, two, color);
}

static int drawStepper(const App *app, TonesControl control, int y, const char *keys, const char *label,
                       const char *value, HitKind kind)
{
    uiStepper(app->tones_focus == control, COLUMN_X, y, COLUMN_W, keys, label, value, kind, 1);
    return y + ROW_STEP;
}

void uiDrawTones(const App *app)
{
    const Config *c = &app->config;
    char text[48];
    drawWheel(app);
    drawPlay(app);
    int y = drawStepper(app, TONES_INSTRUMENT, COLUMN_Y, "X", T("Instrument"), instrumentName(c->instrument), HIT_INSTRUMENT);
    y = drawStrings(app, y);
    if (appTonesHas(app, TONES_STRING_NOTE)) {
        tuningNoteName(c->tone_note, c->note_names, true, text, sizeof(text));
        y = drawStepper(app, TONES_STRING_NOTE, y, "", T("This string's note"), text, HIT_CUSTOM_NOTE);
    }
    snprintf(text, sizeof(text), "%d", c->tone_note / 12 - 1);
    y = drawStepper(app, TONES_OCTAVE, y, "", T("Octave"), text, HIT_OCTAVE);
    y = drawStepper(app, TONES_SOUND, y, "Y", T("Sound"), soundName(c->tone_sound), HIT_WAVE);
    snprintf(text, sizeof(text), "%d Hz", c->a4);
    y = drawStepper(app, TONES_A4, y, "L R", T("A4"), text, HIT_A4);
    drawHints(app, y + 8);
}
