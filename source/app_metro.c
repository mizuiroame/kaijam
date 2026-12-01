// SPDX-License-Identifier: MIT
// The Metronome tab: what its buttons and touches do.
#include <math.h>
#include <string.h>

#include "app.h"
#include "buttons.h"

#define DRAG_PIXELS 4.0f  // For each beat per minute.
#define STEP_BIG 10
#define NS_PER_MS 1000000ll

static void send(App *app, EngineCommand c)
{
    engineSend(app->engine, ENGINE_FROM_APP, &c);  // Full: no sound takes them, so nothing is lost by it.
}

static void sendBar(App *app)
{
    const Config *c = &app->config;
    EngineCommand command = {.type = ENGINE_METRO_BAR,
                             .bar = {.beats = c->beats, .subdivision = c->subdivision}};
    memcpy(command.bar.accents, c->accents[c->beats], METER_BEATS_MAX);
    send(app, command);
}

void appMetroSync(App *app)
{
    const Config *c = &app->config;
    send(app, (EngineCommand){.type = ENGINE_METRO_BPM, .id = c->bpm});
    send(app, (EngineCommand){.type = ENGINE_METRO_CLICK, .kind = c->click_sound});
    send(app, (EngineCommand){.type = ENGINE_CLICK_VOLUME, .value = (float)c->click_volume / 100.0f});
    send(app, (EngineCommand){.type = ENGINE_TONE_VOLUME, .value = (float)c->tone_volume / 100.0f});
    sendBar(app);
}

void appMetroToggle(App *app)
{
    app->metro_on = !app->metro_on;
    beatLightReset(&app->light);
    if (app->metro_on)
        sendBar(app);
    send(app, (EngineCommand){.type = app->metro_on ? ENGINE_METRO_START : ENGINE_METRO_STOP});
}

void appMetroSetBpm(App *app, int bpm, uint64_t now_ns)
{
    bpm = metroClampBpm(bpm);
    if (bpm == app->config.bpm)
        return;
    app->config.bpm = bpm;
    send(app, (EngineCommand){.type = ENGINE_METRO_BPM, .id = bpm});
    appChanged(app, now_ns);
}

static void setMeter(App *app, Meter m, uint64_t now_ns)
{
    app->config.beats = m.beats;
    app->config.beat_unit = m.unit;
    if (app->accents_cursor >= m.beats)
        app->accents_cursor = m.beats - 1;
    sendBar(app);
    appChanged(app, now_ns);
}

static Meter meter(const App *app)
{
    return (Meter){app->config.beats, app->config.beat_unit};
}

void appMetroBeats(App *app, int delta, uint64_t now_ns)
{
    Meter m = meter(app);
    m.beats = (m.beats - 1 + delta + METER_BEATS_MAX) % METER_BEATS_MAX + 1;
    setMeter(app, m, now_ns);
}

// The tempo counts the new note: the same number, and the same clicks.
void appMetroUnit(App *app, int delta, uint64_t now_ns)
{
    Meter m = meter(app);
    m.unit = meterStepUnit(m.unit, delta);
    setMeter(app, m, now_ns);
}

void appMetroPreset(App *app, int delta, uint64_t now_ns)
{
    setMeter(app, meterStepPreset(meter(app), delta), now_ns);
}

void appMetroSubdivision(App *app, int delta, uint64_t now_ns)
{
    Config *c = &app->config;
    c->subdivision = (c->subdivision - 1 + delta + METRO_SUBDIVISION_MAX) % METRO_SUBDIVISION_MAX + 1;
    sendBar(app);
    appChanged(app, now_ns);
}

void appMetroAccent(App *app, int beat, uint64_t now_ns)
{
    Config *c = &app->config;
    if (beat < 0 || beat >= c->beats)
        return;
    uint8_t *accent = &c->accents[c->beats][beat];
    *accent = (uint8_t)meterNextAccent(*accent);
    sendBar(app);
    appChanged(app, now_ns);
}

void appMetroTap(App *app, uint64_t tap_ns, uint64_t now_ns)
{
    int bpm = tapAdd(&app->tap, tap_ns);
    if (bpm)
        appMetroSetBpm(app, bpm, now_ns);
}

void appMetroDrag(App *app, int dy, uint64_t now_ns)
{
    app->drag_bpm -= (float)dy / DRAG_PIXELS;
    int whole = (int)app->drag_bpm;
    app->drag_bpm -= (float)whole;
    appMetroSetBpm(app, app->config.bpm + whole, now_ns);
}

bool appMetroBeat(const App *app, uint64_t now_ns, BeatShown *out)
{
    if (!app->metro_on)
        return false;
    PlayClock clock = audioOutClock();
    int64_t delay = (int64_t)app->config.light_delay * METRO_RATE / 1000;
    return beatLightAt(&app->light, playClockHeard(&clock, now_ns), delay, out);
}

// The row of beats has the buttons: left and right pick one, A changes it.
static void accentsButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    int beats = app->config.beats;
    if (pressed & BUTTONS_LEFT)
        app->accents_cursor = (app->accents_cursor + beats - 1) % beats;
    if (pressed & BUTTONS_RIGHT)
        app->accents_cursor = (app->accents_cursor + 1) % beats;
    if (pressed & HidNpadButton_A)
        appMetroAccent(app, app->accents_cursor, now_ns);
    if (pressed & HidNpadButton_B)
        app->focus = FOCUS_NONE;
}

// The bar has the buttons: left and right go through its beats, its note and
// the usual bars; up and down change the one picked.
static void barButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & BUTTONS_LEFT)
        app->bar_field = (BarField)((app->bar_field + BAR_FIELDS - 1) % BAR_FIELDS);
    if (pressed & BUTTONS_RIGHT)
        app->bar_field = (BarField)((app->bar_field + 1) % BAR_FIELDS);
    int delta = (pressed & BUTTONS_UP) ? 1 : (pressed & BUTTONS_DOWN) ? -1 : 0;
    if (delta && app->bar_field == BAR_BEATS)
        appMetroBeats(app, delta, now_ns);
    else if (delta && app->bar_field == BAR_UNIT)
        appMetroUnit(app, delta, now_ns);
    else if (delta)
        appMetroPreset(app, delta, now_ns);
    if (pressed & HidNpadButton_A)
        appMetroToggle(app);
    if (pressed & HidNpadButton_B)
        app->focus = FOCUS_NONE;
}

// A button that gives the arrows to something, or takes them back.
static void switchFocus(App *app, MetroFocus focus, BarField field)
{
    bool same = app->focus == focus && (focus != FOCUS_BAR || app->bar_field == field);
    app->focus = same ? FOCUS_NONE : focus;
    if (focus == FOCUS_BAR)
        app->bar_field = field;
}

// X: the bar's beats. The left stick pressed: its note. The right one: the accents.
static bool focusButtons(App *app, uint64_t pressed)
{
    if (pressed & HidNpadButton_X)
        switchFocus(app, FOCUS_BAR, BAR_BEATS);
    else if (pressed & HidNpadButton_StickL)
        switchFocus(app, FOCUS_BAR, BAR_UNIT);
    else if (pressed & HidNpadButton_StickR)
        switchFocus(app, FOCUS_ACCENTS, BAR_BEATS);
    else
        return false;
    return true;
}

void appMetroButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & HidNpadButton_L)
        appMetroSubdivision(app, -1, now_ns);
    if (pressed & HidNpadButton_R)
        appMetroSubdivision(app, 1, now_ns);
    if ((pressed & HidNpadButton_Y) && !app->live_taps)
        appMetroTap(app, now_ns, now_ns);
    if (focusButtons(app, pressed))
        return;
    if (app->focus == FOCUS_ACCENTS) {
        accentsButtons(app, pressed, now_ns);
        return;
    }
    if (app->focus == FOCUS_BAR) {
        barButtons(app, pressed, now_ns);
        return;
    }
    int bpm = app->config.bpm;
    bpm += (pressed & BUTTONS_UP) ? 1 : (pressed & BUTTONS_DOWN) ? -1 : 0;
    bpm += (pressed & BUTTONS_RIGHT) ? STEP_BIG : (pressed & BUTTONS_LEFT) ? -STEP_BIG : 0;
    appMetroSetBpm(app, bpm, now_ns);
    if (pressed & HidNpadButton_A)
        appMetroToggle(app);
}
