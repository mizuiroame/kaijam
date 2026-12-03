// SPDX-License-Identifier: MIT
// The Metronome tab: what its buttons and touches do.
#include <math.h>
#include <string.h>

#include "app.h"
#include "buttons.h"
#include "practice.h"

#define DRAG_PIXELS 4.0f  // For each beat per minute.
#define STEP_BIG 10
#define NS_PER_MS 1000000ll

static void send(App *app, EngineCommand c)
{
    engineSend(app->engine, ENGINE_FROM_APP, &c);  // Full: no sound takes them, so nothing is lost by it.
}

static void sendBar(App *app)
{
    send(app, (EngineCommand){.type = ENGINE_METRO_BAR, .bar = practiceBar(&app->config)});
}

void appMetroSendPractice(App *app)
{
    send(app, (EngineCommand){.type = ENGINE_METRO_PRACTICE, .practice = practiceOf(&app->config)});
}

void appMetroSync(App *app)
{
    const Config *c = &app->config;
    send(app, (EngineCommand){.type = ENGINE_METRO_BPM, .id = c->bpm});
    send(app, (EngineCommand){.type = ENGINE_METRO_CLICK, .kind = c->click_sound});
    send(app, (EngineCommand){.type = ENGINE_CLICK_VOLUME, .value = (float)c->click_volume / 100.0f});
    send(app, (EngineCommand){.type = ENGINE_TONE_VOLUME, .value = (float)c->tone_volume / 100.0f});
    send(app, (EngineCommand){.type = ENGINE_INST_VOLUME, .value = (float)c->inst_volume / 100.0f});
    sendBar(app);
    appMetroSendPractice(app);
}

void appMetroToggle(App *app)
{
    app->metro_on = !app->metro_on;
    beatLightReset(&app->light);
    app->metro_bars = 0;  // The practice counter starts again.
    app->metro_started_ns = 0;
    if (app->metro_on) {
        sendBar(app);
        appMetroSendPractice(app);
    }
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
    practiceStepSubdivision(c, delta);
    sendBar(app);
    appChanged(app, now_ns);
}

// Dotted counting on or off (compound bars only): the music keeps its speed.
void appMetroDotted(App *app, uint64_t now_ns)
{
    if (!practiceToggleDotted(&app->config))
        return;
    tapReset(&app->tap);  // Taps before counted the other note.
    send(app, (EngineCommand){.type = ENGINE_METRO_BPM, .id = app->config.bpm});
    sendBar(app);
    appMetroSendPractice(app);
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

void appMetroPractice(App *app, int delta, uint64_t now_ns)
{
    practiceStepMode(&app->config, delta);
    appMetroSendPractice(app);
    appChanged(app, now_ns);
}

void appMetroTap(App *app, uint64_t tap_ns, uint64_t now_ns)
{
    int bpm = tapAdd(&app->tap, tap_ns);
    if (bpm)
        appMetroSetBpm(app, bpm, now_ns);
}

void appMetroDrag(App *app, int dx, uint64_t now_ns)
{
    app->drag_bpm += (float)dx / DRAG_PIXELS;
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

// Left and right on the control with the ring.
static void change(App *app, int delta, uint64_t now_ns)
{
    int beats = app->config.beats;
    switch (app->metro_focus) {
    case METRO_ACCENTS: app->accents_cursor = (app->accents_cursor + delta + beats) % beats; break;
    case METRO_NUMERATOR: appMetroBeats(app, delta, now_ns); break;
    case METRO_DENOMINATOR: appMetroUnit(app, delta, now_ns); break;
    case METRO_USUAL: appMetroPreset(app, delta, now_ns); break;
    case METRO_SUBDIVISION: appMetroSubdivision(app, delta, now_ns); break;
    case METRO_PRACTICE: appMetroPractice(app, delta, now_ns); break;
    case METRO_COUNT: appMetroDotted(app, now_ns); break;
    default: appMetroSetBpm(app, app->config.bpm + delta, now_ns); break;
    }
}

void appMetroButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    int focus = (int)app->metro_focus, way = (pressed & BUTTONS_DOWN) ? 1 : (pressed & BUTTONS_UP) ? -1 : 0;
    if (way) {
        focus = (focus + way + METRO_CONTROLS) % METRO_CONTROLS;
        if (focus == METRO_COUNT && !practiceCompound(&app->config))  // Only compound bars have it.
            focus = (focus + way + METRO_CONTROLS) % METRO_CONTROLS;
    }
    if (pressed & HidNpadButton_X)  // To the time signature, and back to the tempo.
        focus = focus == METRO_NUMERATOR ? METRO_TEMPO : METRO_NUMERATOR;
    if (pressed & HidNpadButton_B)
        focus = METRO_TEMPO;
    app->metro_focus = (MetroControl)focus;
    if (pressed & BUTTONS_LEFT)
        change(app, -1, now_ns);
    if (pressed & BUTTONS_RIGHT)
        change(app, 1, now_ns);
    if (pressed & HidNpadButton_L)
        appMetroSetBpm(app, app->config.bpm - STEP_BIG, now_ns);
    if (pressed & HidNpadButton_R)
        appMetroSetBpm(app, app->config.bpm + STEP_BIG, now_ns);
    if ((pressed & HidNpadButton_Y) && !app->live_taps)
        appMetroTap(app, now_ns, now_ns);
    if ((pressed & HidNpadButton_A) && app->metro_focus == METRO_ACCENTS)
        appMetroAccent(app, app->accents_cursor, now_ns);
    else if (pressed & HidNpadButton_A)
        appMetroToggle(app);
}
