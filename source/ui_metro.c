// SPDX-License-Identifier: MIT
// The Metronome tab.
#include <stdio.h>

#include "lang.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"

#define CENTER_X (GFX_WIDTH / 2)
#define BPM_CY 154.0f
#define BPM_PX 150
#define BPM_HIT_W 320
#define BEATS_Y 276
#define BEAT_H 84
#define BEAT_W_MAX 84
#define BEAT_GAP 12
#define BEATS_W (GFX_WIDTH - 2 * MARGIN - 120)
#define SUB_Y (BEATS_Y + BEAT_H + 22)
#define CONTROLS_Y 406
#define CONTROLS_GAP 10
#define CONTROLS_W 560
#define BUTTONS_Y 554
#define BUTTON_W 340
#define BUTTON_H 68
#define FLASH_FRAMES (METRO_RATE * 3 / 10)  // How long a beat's light fades.

// What the tempo counts: the bar's note.
static const char *unitPerMinute(int unit)
{
    switch (unit) {
    case 1: return T("whole notes per minute");
    case 2: return T("half notes per minute");
    case 8: return T("eighth notes per minute");
    case 16: return T("sixteenth notes per minute");
    default: return T("quarter notes per minute");
    }
}

static void drawTempo(const App *app)
{
    char text[16];
    snprintf(text, sizeof(text), "%d", app->config.bpm);
    uiHitAdd(CENTER_X - BPM_HIT_W / 2, 70, BPM_HIT_W, 190, HIT_BPM, 0);  // Under its buttons.
    fontDrawCentered(FONT_BOLD, BPM_PX, CENTER_X, BPM_CY, text, COLOR_TEXT);
    fontDrawCentered(FONT_REGULAR, 22, CENTER_X, BPM_CY + 86, unitPerMinute(app->config.beat_unit), COLOR_DIM);
    uiRoundButton(CENTER_X - 220, BPM_CY, 36, "-", HIT_BPM_STEP, -1);
    uiRoundButton(CENTER_X + 220, BPM_CY, 36, "+", HIT_BPM_STEP, 1);
    uiRoundButton(CENTER_X - 330, BPM_CY, 36, "-10", HIT_BPM_STEP, -10);
    uiRoundButton(CENTER_X + 330, BPM_CY, 36, "+10", HIT_BPM_STEP, 10);
}

// A beat: three steps high, as many filled as its accent is loud. glow: 0 to 255, its light.
static void drawBeat(const App *app, int i, int x, int w, unsigned glow)
{
    int accent = app->config.accents[app->config.beats][i], step_h = (BEAT_H - 2 * 6) / 3;
    if (app->focus == FOCUS_ACCENTS && app->accents_cursor == i)
        gfxFillRoundRect(x - 4, BEATS_Y - 4, w + 8, BEAT_H + 8, 14, COLOR_TEXT);
    gfxFillRoundRect(x, BEATS_Y, w, BEAT_H, 10, gfxMix(COLOR_SURFACE, COLOR_ACCENT, accent ? glow : glow / 3));
    for (int s = 0; s < 3; s++) {
        bool on = s < accent;
        Color color = on ? gfxMix(GFX_RGB(0x6E, 0x6E, 0x7C), COLOR_TEXT, glow) : COLOR_SURFACE_HI;
        gfxFillRoundRect(x + 8, BEATS_Y + BEAT_H - 8 - (s + 1) * step_h + 4, w - 16, step_h - 5, 5, color);
    }
    uiHitAdd(x - BEAT_GAP / 2, BEATS_Y - 10, w + BEAT_GAP, BEAT_H + 20, HIT_BEAT, i);
}

static void drawBeats(const App *app, uint64_t now_ns)
{
    int beats = app->config.beats;
    int w = (BEATS_W - (beats - 1) * BEAT_GAP) / beats;
    w = w > BEAT_W_MAX ? BEAT_W_MAX : w;
    int total = beats * w + (beats - 1) * BEAT_GAP, x = CENTER_X - total / 2;
    BeatShown shown = {0};
    bool lit = appMetroBeat(app, now_ns, &shown);
    unsigned glow = lit && shown.age < FLASH_FRAMES ? 255 - 255 * shown.age / FLASH_FRAMES : 0;
    uiDrawButton(x - 40, BEATS_Y + BEAT_H / 2.0f, "RS", COLOR_SURFACE_HI, COLOR_DIM);
    for (int i = 0; i < beats; i++) {
        bool on = lit && shown.beat == i;
        unsigned beat_glow = !on ? 0 : shown.sub == 0 ? glow : glow / 3;
        drawBeat(app, i, x + i * (w + BEAT_GAP), w, beat_glow);
        if (on)
            gfxFillRoundRect(x + i * (w + BEAT_GAP), BEATS_Y + BEAT_H + 6, w, 4, 2, COLOR_ACCENT);
    }
    int subs = app->config.subdivision;
    for (int s = 0; subs > 1 && s < subs; s++)
        gfxFillCircle(CENTER_X + s * 30 - (subs - 1) * 15, SUB_Y, 8,
                      lit && shown.sub == s ? COLOR_ACCENT : COLOR_SURFACE_HI);
}

static const char *subdivisionName(int subdivision)
{
    static const char *const NAMES[METRO_SUBDIVISION_MAX] = {N_("Beats only"), N_("In 2"), N_("In 3 (triplets)"), N_("In 4")};
    return subdivision >= 1 && subdivision <= METRO_SUBDIVISION_MAX ? T(NAMES[subdivision - 1]) : "";
}

// One of the bar's choices, with a ring while the arrows change it.
static void drawBarField(const App *app, BarField field, int x, int y, const char *keys, const char *label,
                         const char *value, HitKind kind)
{
    if (app->focus == FOCUS_BAR && app->bar_field == field)
        gfxFillRoundRect(x - 3, y - 3, CONTROLS_W + 6, STEPPER_H + 6, 15, COLOR_TEXT);
    uiStepper(x, y, CONTROLS_W, keys, label, value, kind, 1);
}

static void drawControls(const App *app)
{
    const Config *c = &app->config;
    int left = CENTER_X - CONTROLS_W - 8, right = CENTER_X + 8, second = CONTROLS_Y + STEPPER_H + CONTROLS_GAP;
    Meter meter = {c->beats, c->beat_unit};
    char text[16];
    snprintf(text, sizeof(text), "%d", c->beats);
    drawBarField(app, BAR_BEATS, left, CONTROLS_Y, "X", T("Beats in the bar"), text, HIT_BAR_BEATS);
    snprintf(text, sizeof(text), "%d", c->beat_unit);
    drawBarField(app, BAR_UNIT, right, CONTROLS_Y, "LS", T("Note of each beat"), text, HIT_BAR_UNIT);
    meterName(meter, text, sizeof(text));
    drawBarField(app, BAR_PRESET, left, second, app->focus == FOCUS_BAR ? "<>" : "", T("Usual bars"),
                 meterPresetOf(meter) >= 0 ? text : T("None of them"), HIT_BAR_PRESET);
    uiStepper(right, second, CONTROLS_W, "L R", T("Subdivision"), subdivisionName(c->subdivision), HIT_SUBDIVISION, 1);
}

void uiDrawMetronome(const App *app, uint64_t now_ns)
{
    drawTempo(app);
    drawBeats(app, now_ns);
    drawControls(app);
    uiBigButton(CENTER_X - BUTTON_W - 8, BUTTONS_Y, BUTTON_W, BUTTON_H, app->focus == FOCUS_ACCENTS ? "-" : "A",
                app->metro_on ? T("Stop") : T("Start"), !app->metro_on, HIT_METRO_PLAY, 0);
    uiBigButton(CENTER_X + 8, BUTTONS_Y, BUTTON_W, BUTTON_H, "Y", T("Tap the tempo"), false, HIT_TAP_TEMPO, 0);
}
