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
                             .bar = {.beats = meterBeats(c->meter), .subdivision = c->subdivision}};
    memcpy(command.bar.accents, c->accents[c->meter], METER_BEATS_MAX);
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

void appMetroMeter(App *app, int delta, uint64_t now_ns)
{
    Config *c = &app->config;
    c->meter = (c->meter + delta + METER_COUNT) % METER_COUNT;
    if (app->accents_cursor >= meterBeats(c->meter))
        app->accents_cursor = meterBeats(c->meter) - 1;
    sendBar(app);
    appChanged(app, now_ns);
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
    if (beat < 0 || beat >= meterBeats(c->meter))
        return;
    uint8_t *accent = &c->accents[c->meter][beat];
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
    int beats = meterBeats(app->config.meter);
    if (pressed & BUTTONS_LEFT)
        app->accents_cursor = (app->accents_cursor + beats - 1) % beats;
    if (pressed & BUTTONS_RIGHT)
        app->accents_cursor = (app->accents_cursor + 1) % beats;
    if (pressed & HidNpadButton_A)
        appMetroAccent(app, app->accents_cursor, now_ns);
    if (pressed & (HidNpadButton_B | HidNpadButton_StickR))
        app->accents_focus = false;
}

void appMetroButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & HidNpadButton_X)
        appMetroMeter(app, 1, now_ns);
    if (pressed & HidNpadButton_L)
        appMetroSubdivision(app, -1, now_ns);
    if (pressed & HidNpadButton_R)
        appMetroSubdivision(app, 1, now_ns);
    if ((pressed & HidNpadButton_Y) && !app->live_taps)
        appMetroTap(app, now_ns, now_ns);
    if (app->accents_focus) {
        accentsButtons(app, pressed, now_ns);
        return;
    }
    int bpm = app->config.bpm;
    bpm += (pressed & BUTTONS_UP) ? 1 : (pressed & BUTTONS_DOWN) ? -1 : 0;
    bpm += (pressed & BUTTONS_RIGHT) ? STEP_BIG : (pressed & BUTTONS_LEFT) ? -STEP_BIG : 0;
    appMetroSetBpm(app, bpm, now_ns);
    if (pressed & HidNpadButton_A)
        appMetroToggle(app);
    if (pressed & HidNpadButton_StickR)
        app->accents_focus = true;
}
