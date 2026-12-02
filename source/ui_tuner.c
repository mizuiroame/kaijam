// SPDX-License-Identifier: MIT
// The Tuner tab.
#include <math.h>
#include <stdio.h>

#include "lang.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"

#define CENTER_X (GFX_WIDTH / 2)
#define TOP_Y 84
#define INSTRUMENT_W 440
#define STRINGS_X (MARGIN + INSTRUMENT_W + 16)
#define STRINGS_W (GFX_WIDTH - MARGIN - STRINGS_X)
#define STRING_GAP 8
#define NOTE_CY 250.0f
#define SCALE_Y 372
#define SCALE_HALF 400        // Pixels for SCALE_CENTS.
#define SCALE_CENTS 50.0
#define SCALE_H 40
#define IN_TUNE_CENTS 4.0
#define CENTS_Y 432
#define STATUS_Y 474
#define ACTION_Y 528
#define ACTION_W 380
#define ACTION_H 60
#define LIMITS_Y 606
#define METER_W 160
#define METER_DB_MIN -85.0f

static bool listening(void)
{
    return micStatus().open;
}

static void drawStrings(const App *app)
{
    Tuning t = appTuning(app);
    if (t.count == 0)
        return;
    int cells = t.count + 1, w = (STRINGS_W - t.count * STRING_GAP) / cells;
    if (app->tuner_focus == TUNER_STRINGS)
        uiFocusRing(STRINGS_X - 4, TOP_Y - 4, STRINGS_W + 8, STEPPER_H + 8, 14);
    uiChip(STRINGS_X, TOP_Y, w, STEPPER_H, T("Auto"), app->tuner_string == TUNER_AUTO, HIT_TUNER_STRING, TUNER_AUTO);
    char name[16];
    for (int i = 0; i < t.count; i++) {
        tuningNoteName(t.notes[i], app->config.note_names, true, name, sizeof(name));
        uiChip(STRINGS_X + (i + 1) * (w + STRING_GAP), TOP_Y, w, STEPPER_H, name, app->tuner_string == i,
               HIT_TUNER_STRING, i);
    }
}

// The red dot while the microphone is open, and how loud it hears.
static void drawMicrophone(const App *app)
{
    bool open = listening();
    int x = MARGIN + 10, y = 172;
    gfxFillCircle(x, y, 8, open ? COLOR_LIVE : COLOR_FAINT);
    fontDrawMiddle(FONT_REGULAR, 18, x + 20, (float)y, open ? T("Microphone on") : T("Microphone off"),
                   open ? COLOR_TEXT : COLOR_DIM);
    gfxFillRoundRect(x - 8, y + 22, METER_W, 8, 4, COLOR_SURFACE_HI);
    float part = open && app->reading.level_db < 0 ? 1.0f - app->reading.level_db / METER_DB_MIN : 0.0f;
    if (part > 0.06f)
        gfxFillRoundRect(x - 8, y + 22, (int)(METER_W * (part > 1 ? 1 : part)), 8, 4, COLOR_ACCENT);
}

// The tuner isn't finished: the console's microphone silences a string plucked again and again.
static void drawWorkInProgress(void)
{
    const char *text = T("Work in progress");
    int w = fontTextWidth(FONT_BOLD, 16, text) + 28, x = GFX_WIDTH - MARGIN - w, y = 158;
    gfxFillRoundRect(x, y, w, 30, 15, COLOR_ERROR);
    fontDrawMiddle(FONT_BOLD, 16, x + 14, (float)(y + 15), text, COLOR_BG);
}

static void drawScale(bool has_note, double cents, Color color)
{
    gfxFillRoundRect(CENTER_X - SCALE_HALF, SCALE_Y, 2 * SCALE_HALF, SCALE_H, 10, COLOR_SURFACE);
    int zone = (int)(IN_TUNE_CENTS / SCALE_CENTS * SCALE_HALF);
    gfxFillRect(CENTER_X - zone, SCALE_Y, 2 * zone, SCALE_H, GFX_RGB(0x22, 0x3A, 0x2A));
    for (int c = -50; c <= 50; c += 10) {
        int h = c % 50 == 0 ? SCALE_H : SCALE_H / 2;
        gfxFillRect(CENTER_X + c * SCALE_HALF / 50 - 1, SCALE_Y + (SCALE_H - h) / 2, 2, h, COLOR_FAINT);
    }
    if (!has_note)
        return;
    double at = cents < -SCALE_CENTS ? -SCALE_CENTS : cents > SCALE_CENTS ? SCALE_CENTS : cents;
    int x = CENTER_X + (int)lround(at / SCALE_CENTS * SCALE_HALF);
    gfxFillRoundRect(x - 5, SCALE_Y - 12, 10, SCALE_H + 24, 5, color);
}

static const char *tuneWhich(double cents)
{
    if (fabs(cents) <= IN_TUNE_CENTS)
        return T("In tune");
    return cents < 0 ? T("Low: tighten the string") : T("High: loosen the string");
}

static const char *statusText(const App *app, bool has_note, double cents)
{
    const TunerReading *r = &app->reading;
    if (!app->config.mic_asked)
        return T("The Tuner listens with the console's microphone. Press A to let it.");
    if (app->mic_failed)
        return T("The microphone isn't available. Settings > About > Diagnostics says why.");
    if (!listening())
        return T("Opening the microphone\xE2\x80\xA6");
    if (app->frozen)
        return T("Frozen. Press A to go on.");
    if (r->hz > 0 && !has_note)
        return T("Not near any of these strings. Choose one, or press X for Every note.");
    if (has_note && r->overtones)
        return T("Heard only by its overtones: check it by ear too.");
    if (has_note)
        return tuneWhich(cents);
    if (r->state == PLUCK_UNCLEAR)
        return app->tuner_string == TUNER_AUTO && appTuning(app).count > 0
                   ? T("Not clear. Choose the string, and pluck it again.")
                   : T("Not clear. Pluck it again, alone and closer to the console.");
    return r->state == PLUCK_LISTENING ? T("Listening\xE2\x80\xA6") : T("Pluck a string near the console.");
}

static void drawNote(const App *app)
{
    double cents = 0;
    int string, note = appTunerNote(app, &cents, &string);
    bool has = note >= 0 && listening(), now = app->reading.state == PLUCK_STEADY || app->frozen;
    Color color = !now ? COLOR_DIM : fabs(cents) <= IN_TUNE_CENTS ? COLOR_GOOD : COLOR_ACCENT;
    char text[64] = "\xE2\x80\x94";
    if (has)
        tuningNoteName(note, app->config.note_names, true, text, sizeof(text));
    fontDrawCentered(FONT_BOLD, 130, CENTER_X, NOTE_CY, text, has ? color : COLOR_FAINT);
    drawScale(has, cents, color);
    if (has) {
        snprintf(text, sizeof(text), T("%+.1f cents  \xC2\xB7  %.2f Hz"), cents, (double)app->reading.hz);
        uiCenteredClipped(FONT_BOLD, 24, CENTER_X, CENTS_Y, 600, text, now ? COLOR_TEXT : COLOR_DIM);
    }
    uiCenteredClipped(FONT_REGULAR, 21, CENTER_X, STATUS_Y, GFX_WIDTH - 2 * MARGIN, statusText(app, has, cents),
                      has && now && !app->reading.overtones ? color : COLOR_TEXT);
}

// Drawn faint, without a target, while it can't act: there's nothing to freeze.
static void drawAction(const App *app)
{
    bool can = !app->config.mic_asked || app->mic_failed || app->frozen || app->reading.hz > 0;
    const char *label = !app->config.mic_asked ? T("Listen")
                        : app->mic_failed      ? T("Try again")
                        : app->frozen          ? T("Go on")
                                               : T("Freeze");
    int x = CENTER_X - ACTION_W / 2;
    if (can) {
        uiBigButton(x, ACTION_Y, ACTION_W, ACTION_H, "A", label, true, HIT_TUNER_ACTION, 0);
        return;
    }
    gfxFillRoundRect(x, ACTION_Y, ACTION_W, ACTION_H, ACTION_H / 2, COLOR_SURFACE);
    uiCenteredClipped(FONT_BOLD, 22, CENTER_X, ACTION_Y + ACTION_H / 2 - 15, ACTION_W, label, COLOR_FAINT);
}

void uiDrawTuner(const App *app)
{
    uiStepper(app->tuner_focus == TUNER_INSTRUMENT, MARGIN, TOP_Y, INSTRUMENT_W, "X", T("Instrument"),
              instrumentName(app->config.instrument), HIT_INSTRUMENT, 1);
    drawStrings(app);
    drawMicrophone(app);
    drawWorkInProgress();
    drawNote(app);
    drawAction(app);
    const char *limits = app->metro_on
                             ? T("The metronome is on, and the microphone hears it: press - to stop it.")
                             : T("For plucked strings. The console's microphone silences a string plucked again and again: "
                                 "say a word,");
    uiCenteredClipped(FONT_REGULAR, 17, CENTER_X, LIMITS_Y, GFX_WIDTH - 2 * MARGIN, limits,
                      app->metro_on ? COLOR_ERROR : COLOR_DIM);
    if (!app->metro_on)
        uiCenteredClipped(FONT_REGULAR, 17, CENTER_X, LIMITS_Y + 25, GFX_WIDTH - 2 * MARGIN,
                          T("and the next pluck is heard. Held sounds (a bow, a voice, a tuning fork) are taken away too."), COLOR_DIM);
}
