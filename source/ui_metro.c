// SPDX-License-Identifier: MIT
// The Metronome tab: the tempo, big, over the beats; beside them the time
// signature, written as one, and what goes with it. The ring is on the
// control that left and right change; up and down move it.
#include <stdio.h>
#include <string.h>

#include "lang.h"
#include "noteglyph.h"
#include "practice.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"

#define LEFT_W 800           // The tempo's side,
#define TEMPO_X (LEFT_W / 2)  // and its middle.
#define TEMPO_CY 182.0f
#define TEMPO_PX 180
#define TEMPO_HIT_W 340
#define TEMPO_RING_W 700
#define TEMPO_RING_Y 80
#define TEMPO_RING_H 222
#define BEATS_Y 330
#define BEAT_H 96
#define BEAT_W_MAX 84
#define BEAT_GAP 12
#define BEAT_GAP_MANY 6      // Over MANY_BEATS.
#define MANY_BEATS 9
#define BEATS_W (LEFT_W - 2 * MARGIN)
#define SUB_Y (BEATS_Y + BEAT_H + 26)
#define BUTTONS_Y 556
#define PRACTICE_Y (BUTTONS_Y - 44)  // The practice counter, over the buttons.
#define BUTTON_W 364
#define BUTTON_H 76
#define SIDE_X 836
#define SIDE_W (GFX_WIDTH - MARGIN - SIDE_X)
#define SIDE_CX (SIDE_X + SIDE_W / 2)
#define CARD_Y 80
#define CARD_H 300
#define NUMBER_PX 84
#define NUMBER_H 112
#define NUMERATOR_Y (CARD_Y + 54)
#define DENOMINATOR_Y (NUMERATOR_Y + NUMBER_H + 12)
#define NUMBER_W 300
#define STEPPERS_Y (CARD_Y + CARD_H + 18)
#define STEPPER_STEP (STEPPER_H + 8)
#define FLASH_FRAMES (METRO_RATE * 3 / 10)  // How long a beat's light fades.

// What the tempo counts: the time signature's note, or its dotted one.
static const char *unitPerMinute(const Config *c)
{
    if (practiceDotted(c))
        return c->beat_unit == 16 ? T("dotted eighth notes per minute") : T("dotted quarter notes per minute");
    switch (c->beat_unit) {
    case 1: return T("whole notes per minute");
    case 2: return T("half notes per minute");
    case 8: return T("eighth notes per minute");
    case 16: return T("sixteenth notes per minute");
    default: return T("quarter notes per minute");
    }
}

// The tempo set; while the speed trainer plays, the one heard.
static int tempoShown(const App *app, uint64_t now_ns)
{
    BeatShown shown;
    if (app->config.trainer_on && appMetroBeat(app, now_ns, &shown) && shown.bpm > 0)
        return shown.bpm;
    return app->config.bpm;
}

static void drawTempo(const App *app, uint64_t now_ns)
{
    char text[16];
    int bpm = tempoShown(app, now_ns);
    snprintf(text, sizeof(text), "%d", bpm);
    if (app->metro_focus == METRO_TEMPO)
        uiFocusRing(TEMPO_X - TEMPO_RING_W / 2, TEMPO_RING_Y, TEMPO_RING_W, TEMPO_RING_H, 24);
    uiHitAdd(TEMPO_X - TEMPO_HIT_W / 2, TEMPO_RING_Y, TEMPO_HIT_W, TEMPO_RING_H, HIT_BPM, 0);  // Under its buttons.
    fontDrawCentered(FONT_BOLD, TEMPO_PX, TEMPO_X, TEMPO_CY, text, COLOR_TEXT);
    char under[160], note[32];  // "♩ = 120  ·  quarter notes per minute  ·  Allegro"
    practiceTempoText(&app->config, bpm, note, sizeof(note));
    snprintf(under, sizeof(under), "%s  ·  %s  ·  %s", note, unitPerMinute(&app->config), metroTempoName(bpm));
    uiCenteredClipped(FONT_REGULAR, 24, TEMPO_X, (int)TEMPO_CY + 78, TEMPO_RING_W - 40, under, COLOR_DIM);
    uiRoundButton(TEMPO_X - 212, TEMPO_CY, 36, "<", HIT_BPM_STEP, -1);
    uiRoundButton(TEMPO_X + 212, TEMPO_CY, 36, ">", HIT_BPM_STEP, 1);
    uiRoundButton(TEMPO_X - 300, TEMPO_CY, 36, "-10", HIT_BPM_STEP, -10);
    uiRoundButton(TEMPO_X + 300, TEMPO_CY, 36, "+10", HIT_BPM_STEP, 10);
    uiDrawButtonCentered(TEMPO_X - 300, TEMPO_CY + 58, "L", COLOR_SURFACE_HI, COLOR_DIM);
    uiDrawButtonCentered(TEMPO_X + 300, TEMPO_CY + 58, "R", COLOR_SURFACE_HI, COLOR_DIM);
}

// A beat: three steps high, as many filled as its accent is loud. glow: 0 to 255, its light.
static void drawBeat(const App *app, int i, int x, int w, int gap, unsigned glow)
{
    int accent = app->config.accents[app->config.beats][i], step_h = (BEAT_H - 2 * 6) / 3, pad = w > 60 ? 8 : 5;
    if (app->metro_focus == METRO_ACCENTS && app->accents_cursor == i)
        gfxFillRoundRect(x - 4, BEATS_Y - 4, w + 8, BEAT_H + 8, 14, COLOR_TEXT);
    gfxFillRoundRect(x, BEATS_Y, w, BEAT_H, 10, gfxMix(COLOR_SURFACE, COLOR_ACCENT, accent ? glow : glow / 3));
    for (int s = 0; s < 3; s++) {
        bool on = s < accent;
        Color color = on ? gfxMix(GFX_RGB(0x6E, 0x6E, 0x7C), COLOR_TEXT, glow) : COLOR_SURFACE_HI;
        gfxFillRoundRect(x + pad, BEATS_Y + BEAT_H - 8 - (s + 1) * step_h + 4, w - 2 * pad, step_h - 5, 5, color);
    }
    uiHitAdd(x - gap / 2, BEATS_Y - 10, w + gap, BEAT_H + 20, HIT_BEAT, i);
}

// Under the beats: the subdivision's dots, or a polyrhythm's, the last one
// played lit (its k-th pulse of beats * cross is the k / beats-th cross click).
static void drawSubs(const App *app, bool lit, const BeatShown *shown)
{
    int cross = practiceCross(&app->config), beats = practicePulses(&app->config);
    int dots = cross ? cross : practiceDotted(&app->config) ? 1 : app->config.subdivision;  // Dotted: the beats are its dots.
    int at = !lit ? -1 : cross ? (shown->beat * cross + shown->sub) / beats : shown->sub;
    Color on = cross ? COLOR_TEXT : COLOR_ACCENT;
    for (int s = 0; dots > 1 && s < dots; s++)
        gfxFillCircle(TEMPO_X + s * 30 - (dots - 1) * 15, SUB_Y, 8, at == s ? on : COLOR_SURFACE_HI);
}

static void drawBeats(const App *app, uint64_t now_ns)
{
    int beats = app->config.beats, gap = beats > MANY_BEATS ? BEAT_GAP_MANY : BEAT_GAP;
    int w = (BEATS_W - (beats - 1) * gap) / beats;
    w = w > BEAT_W_MAX ? BEAT_W_MAX : w;
    int total = beats * w + (beats - 1) * gap, x = TEMPO_X - total / 2;
    BeatShown shown = {0};
    bool lit = appMetroBeat(app, now_ns, &shown);
    unsigned glow = lit && shown.age < FLASH_FRAMES ? 255 - 255 * shown.age / FLASH_FRAMES : 0;
    // Dotted, a pulse is 3 of the bar's notes: its subdivision lights the 2nd and 3rd.
    bool dotted = practiceDotted(&app->config) && !practiceCross(&app->config);
    int sub = dotted && practiceSubdivision(&app->config) == 3 ? shown.sub : 0;
    int lit_note = !lit ? -1 : practiceWrittenBeat(&app->config, shown.beat) + sub;
    for (int i = 0; i < beats; i++) {
        bool on = lit_note == i;
        unsigned beat_glow = !on ? 0 : shown.sub == 0 ? glow : glow / 3;
        drawBeat(app, i, x + i * (w + gap), w, gap, beat_glow);
        if (on)
            gfxFillRoundRect(x + i * (w + gap), BEATS_Y + BEAT_H + 6, w, 4, 2, COLOR_ACCENT);
    }
    drawSubs(app, lit, &shown);
    if (app->metro_focus == METRO_ACCENTS)
        uiCenteredClipped(FONT_REGULAR, 18, TEMPO_X, SUB_Y + 22, BEATS_W, T("A changes how loud this beat is"), COLOR_DIM);
    else if (lit && shown.bar_number < 0)
        uiCenteredClipped(FONT_BOLD, 20, TEMPO_X, SUB_Y + 22, BEATS_W, T("Count-in"), COLOR_ACCENT);
    else if (lit && shown.muted)
        uiCenteredClipped(FONT_BOLD, 20, TEMPO_X, SUB_Y + 22, BEATS_W, T("Silent bar: keep the time"), COLOR_ACCENT);
}

// One of the signature's numbers, between its arrows; a tap on either side steps it.
static void drawNumber(const App *app, MetroControl control, int y, int number, HitKind kind)
{
    char text[8];
    float cy = (float)y + NUMBER_H / 2.0f;
    snprintf(text, sizeof(text), "%d", number);
    if (app->metro_focus == control)
        uiFocusRing(SIDE_CX - NUMBER_W / 2, y, NUMBER_W, NUMBER_H, 18);
    fontDrawCentered(FONT_BOLD, NUMBER_PX, SIDE_CX, cy, text, COLOR_ACCENT);
    gfxFillTriangleLeft(SIDE_CX - 122, (int)cy - 14, 18, 28, COLOR_DIM);
    gfxFillTriangleRight(SIDE_CX + 104, (int)cy - 14, 18, 28, COLOR_DIM);
    uiHitAdd(SIDE_CX - NUMBER_W / 2, y, NUMBER_W / 2, NUMBER_H, kind, -1);
    uiHitAdd(SIDE_CX, y, NUMBER_W / 2, NUMBER_H, kind, 1);
}

static void drawSignature(const App *app)
{
    gfxFillRoundRect(SIDE_X, CARD_Y, SIDE_W, CARD_H, 16, COLOR_SURFACE);
    uiDrawButton(SIDE_X + 16, CARD_Y + 28.0f, "X", COLOR_SURFACE_HI, COLOR_DIM);
    fontDrawMiddle(FONT_REGULAR, 18, SIDE_X + 48, CARD_Y + 28.0f, T("Time signature"), COLOR_DIM);
    drawNumber(app, METRO_NUMERATOR, NUMERATOR_Y, app->config.beats, HIT_BAR_BEATS);
    drawNumber(app, METRO_DENOMINATOR, DENOMINATOR_Y, app->config.beat_unit, HIT_BAR_UNIT);
    gfxFillRoundRect(SIDE_CX - 62, NUMERATOR_Y + NUMBER_H + 4, 124, 5, 2, COLOR_TEXT);
}

// What the tempo counts, as its note. Only a compound bar can choose: others show theirs, dim.
static void drawCount(const App *app, int y)
{
    const Config *c = &app->config;
    char note[4], text[64];
    bool dotted = practiceDotted(c);
    noteGlyphText(dotted ? c->beat_unit / 2 : c->beat_unit, dotted, note);
    if (practiceCompound(c)) {
        uiStepper(app->metro_focus == METRO_COUNT, SIDE_X, y, SIDE_W, "", T("Tempo counts"), note, HIT_METRO_COUNT, 1);
        return;
    }
    gfxFillRoundRect(SIDE_X, y, SIDE_W, STEPPER_H, 12, COLOR_SURFACE);
    snprintf(text, sizeof(text), "%s  %s", T("Tempo counts"), note);
    uiCenteredClipped(FONT_REGULAR, 18, SIDE_CX, y + 16, SIDE_W - 40, text, COLOR_DIM);
}

static void drawSteppers(const App *app)
{
    Meter meter = {app->config.beats, app->config.beat_unit};
    char text[16], subdivision[48];
    practiceSubdivisionName(&app->config, subdivision, sizeof(subdivision));
    meterName(meter, text, sizeof(text));
    uiStepper(app->metro_focus == METRO_USUAL, SIDE_X, STEPPERS_Y, SIDE_W, "", T("Usual ones"),
              meterPresetOf(meter) >= 0 ? text : T("Other"), HIT_BAR_PRESET, 1);
    uiStepper(app->metro_focus == METRO_SUBDIVISION, SIDE_X, STEPPERS_Y + STEPPER_STEP, SIDE_W, "", T("Subdivision"),
              subdivision, HIT_SUBDIVISION, 1);
    uiStepper(app->metro_focus == METRO_PRACTICE, SIDE_X, STEPPERS_Y + 2 * STEPPER_STEP, SIDE_W, "", T("Practice"),
              practiceModeName(practiceMode(&app->config)), HIT_PRACTICE, 1);
    drawCount(app, STEPPERS_Y + 3 * STEPPER_STEP);
}

// While it plays: the bar it's in and the time since Start, for practice;
// and where the speed trainer goes, or how silent bars go, if they are on.
static void drawPractice(const App *app, uint64_t now_ns)
{
    char text[192] = "", plan[96] = "";
    char to[32];
    practiceTempoText(&app->config, app->config.trainer_to, to, sizeof(to));
    if (app->config.trainer_on)
        snprintf(plan, sizeof(plan), T("Speed trainer: up to %s"), to);
    else if (app->config.mute_on)
        snprintf(plan, sizeof(plan), T("Bars: %d played, %d silent"), app->config.mute_play, app->config.mute_bars);
    if (app->metro_on && app->metro_started_ns && app->metro_bars >= 1) {
        unsigned seconds = (unsigned)((now_ns - app->metro_started_ns) / 1000000000ull);
        snprintf(text, sizeof(text), T("Bar %d  ·  %u:%02u"), app->metro_bars, seconds / 60, seconds % 60);
    }
    if (plan[0]) {
        size_t used = strlen(text);
        snprintf(text + used, sizeof(text) - used, "%s%s", used ? "  ·  " : "", plan);
    }
    if (text[0])
        uiCenteredClipped(FONT_REGULAR, 20, TEMPO_X, PRACTICE_Y, BEATS_W, text, COLOR_DIM);
}

void uiDrawMetronome(const App *app, uint64_t now_ns)
{
    drawPractice(app, now_ns);
    drawTempo(app, now_ns);
    drawBeats(app, now_ns);
    drawSignature(app);
    drawSteppers(app);
    uiBigButton(TEMPO_X - BUTTON_W - 8, BUTTONS_Y, BUTTON_W, BUTTON_H, app->metro_focus == METRO_ACCENTS ? "-" : "A",
                app->metro_on ? T("Stop") : T("Start"), !app->metro_on, HIT_METRO_PLAY, 0);
    uiBigButton(TEMPO_X + 8, BUTTONS_Y, BUTTON_W, BUTTON_H, "Y", T("Tap the tempo"), false, HIT_TAP_TEMPO, 0);
}
