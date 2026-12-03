// SPDX-License-Identifier: MIT
// The Piano and the Pads tabs: their sound, octave, pedal and kit, the keys
// played with the buttons, and how long a finger's note took to leave.
#include <stdio.h>
#include <stdlib.h>

#include "app.h"
#include "audio_out.h"
#include "buttons.h"
#include "gm.h"
#include "lang.h"
#include "liveinput.h"

#define LAYOUT_W 1280  // The screen, in layout pixels.
#define PIANO_X 32
#define KEYS_TOP 164
#define KEYS_BOTTOM 650
#define PADS_W 760
#define LATENCY_MAX_US 1000000  // Longer is a clock that moved, not a note.
#define CHANNELS_MASK (1u << GM_CH_PIANO | 1u << GM_CH_PADS)

KeysLayout appKeysLayout(const App *app)
{
    KeysLayout k = {KEYS_NONE, 0, 0, 0, 0, app->config.piano_octave};
    if (app->overlay != OVERLAY_NONE)
        return k;
    if (app->view == VIEW_PIANO)
        k = (KeysLayout){KEYS_PIANO, PIANO_X, KEYS_TOP, LAYOUT_W - 2 * PIANO_X, KEYS_BOTTOM - KEYS_TOP,
                         app->config.piano_octave};
    else if (app->view == VIEW_PADS)
        k = (KeysLayout){KEYS_DRUMS, (LAYOUT_W - PADS_W) / 2, KEYS_TOP, PADS_W, KEYS_BOTTOM - KEYS_TOP, 0};
    return k;
}

static void send(App *app, EngineCommand c)
{
    engineSend(app->engine, ENGINE_FROM_APP, &c);
}

void appKeysSync(App *app)
{
    const Config *c = &app->config;
    send(app, (EngineCommand){.type = ENGINE_PROGRAM, .kind = GM_CH_PIANO, .id = gmSoundProgram(c->piano_sound)});
    send(app, (EngineCommand){.type = ENGINE_PEDAL, .kind = GM_CH_PIANO, .id = c->piano_sustain});
    send(app, (EngineCommand){.type = ENGINE_PROGRAM, .kind = GM_CH_PADS, .id = c->pads_kit ? GM_KIT_ELECTRONIC : 0});
}

static void buttonOff(App *app)
{
    if (app->keys_button_note < 0)
        return;
    send(app, (EngineCommand){.type = ENGINE_NOTE_OFF, .kind = app->keys_button_channel, .id = app->keys_button_note});
    app->keys_button_note = -1;
}

void appKeysRelease(App *app)
{
    buttonOff(app);
    send(app, (EngineCommand){.type = ENGINE_KEYS_UP, .id = (int)CHANNELS_MASK});
}

static void play(App *app, int channel, int note)
{
    send(app, (EngineCommand){.type = ENGINE_NOTE_ON, .kind = channel, .id = note, .accent = KEYS_VELOCITY});
    app->keys_sent++;
}

void appPianoSound(App *app, int delta, uint64_t now_ns)
{
    app->config.piano_sound = ((app->config.piano_sound + delta) % GM_SOUND_COUNT + GM_SOUND_COUNT) % GM_SOUND_COUNT;
    appKeysSync(app);
    appChanged(app, now_ns);
}

void appPianoOctave(App *app, int delta, uint64_t now_ns)
{
    int octave = app->config.piano_octave + delta;
    if (octave < KEYS_OCTAVE_MIN || octave > KEYS_OCTAVE_MAX)
        return;
    buttonOff(app);
    app->config.piano_octave = octave;
    appChanged(app, now_ns);
}

void appPianoSustain(App *app, uint64_t now_ns)
{
    app->config.piano_sustain = !app->config.piano_sustain;
    appKeysSync(app);
    appChanged(app, now_ns);
}

void appPadsKit(App *app, uint64_t now_ns)
{
    app->config.pads_kit = !app->config.pads_kit;
    appKeysSync(app);
    appChanged(app, now_ns);
}

void appKeysTap(App *app, int note)
{
    KeysLayout k = appKeysLayout(app);
    int channel = k.kind == KEYS_DRUMS ? GM_CH_PADS : GM_CH_PIANO;
    for (int i = 0; i < keysNoteCount(&k); i++) {
        if (keysNote(&k, i) != note)
            continue;
        if (k.kind == KEYS_DRUMS) {
            app->pads_focus = PADS_PADS;
            app->pads_cursor = i;
        } else {
            app->piano_focus = PIANO_KEYS;
            app->piano_cursor = i;
        }
    }
    if (app->live_taps)
        return;  // The live thread played it when the finger came down.
    play(app, channel, note);
    send(app, (EngineCommand){.type = ENGINE_NOTE_OFF, .kind = channel, .id = note});
}

// A on the key or pad picked: it sounds until A is let go.
static void buttonPlay(App *app)
{
    KeysLayout k = appKeysLayout(app);
    bool pads = k.kind == KEYS_DRUMS;
    int note = keysNote(&k, pads ? app->pads_cursor : app->piano_cursor);
    if (note < 0)
        return;
    buttonOff(app);
    play(app, pads ? GM_CH_PADS : GM_CH_PIANO, note);
    app->keys_button_note = note;
    app->keys_button_channel = pads ? GM_CH_PADS : GM_CH_PIANO;
}

static int step(int value, int delta, int count)
{
    return ((value + delta) % count + count) % count;
}

static void pianoChange(App *app, int delta, uint64_t now_ns)
{
    switch (app->piano_focus) {
    case PIANO_SOUND: appPianoSound(app, delta, now_ns); break;
    case PIANO_OCTAVE: appPianoOctave(app, delta, now_ns); break;
    case PIANO_SUSTAIN: appPianoSustain(app, now_ns); break;
    default: {
        KeysLayout k = appKeysLayout(app);
        app->piano_cursor = step(app->piano_cursor, delta, keysNoteCount(&k));
        break;
    }
    }
}

static void pianoButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & (BUTTONS_UP | BUTTONS_DOWN))
        app->piano_focus = (PianoControl)step(app->piano_focus, pressed & BUTTONS_UP ? -1 : 1, PIANO_CONTROLS);
    if (pressed & (BUTTONS_LEFT | BUTTONS_RIGHT))
        pianoChange(app, pressed & BUTTONS_LEFT ? -1 : 1, now_ns);
    if (pressed & HidNpadButton_A) {
        if (app->piano_focus == PIANO_KEYS)
            buttonPlay(app);
        else
            pianoChange(app, 1, now_ns);
    }
    if (pressed & HidNpadButton_X)
        appPianoSound(app, 1, now_ns);
    if (pressed & HidNpadButton_Y)
        appPianoSustain(app, now_ns);
    if (pressed & HidNpadButton_L)
        appPianoOctave(app, -1, now_ns);
    if (pressed & HidNpadButton_R)
        appPianoOctave(app, 1, now_ns);
}

static void padsButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & (BUTTONS_UP | BUTTONS_DOWN))
        app->pads_focus = (PadsControl)step(app->pads_focus, pressed & BUTTONS_UP ? -1 : 1, PADS_CONTROLS);
    if (pressed & (BUTTONS_LEFT | BUTTONS_RIGHT)) {
        int delta = pressed & BUTTONS_LEFT ? -1 : 1;
        if (app->pads_focus == PADS_KIT)
            appPadsKit(app, now_ns);
        else
            app->pads_cursor = step(app->pads_cursor, delta, KEYS_PADS);
    }
    if (pressed & HidNpadButton_A) {
        if (app->pads_focus == PADS_PADS)
            buttonPlay(app);
        else
            appPadsKit(app, now_ns);
    }
    if (pressed & HidNpadButton_X)
        appPadsKit(app, now_ns);
}

void appKeysButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (app->view == VIEW_PIANO)
        pianoButtons(app, pressed, now_ns);
    else
        padsButtons(app, pressed, now_ns);
}

void appKeysHeld(App *app, uint64_t held)
{
    if (!(held & HidNpadButton_A))
        buttonOff(app);
}

void appKeysSounding(const App *app, uint64_t held[2])
{
    liveInputHeld(held);
    int note = app->keys_button_note;
    if (note >= 0 && note < 128)
        held[note >> 6] |= 1ull << (note & 63);
}

void appKeysUpdate(App *app)
{
    EngineProbe probe;
    PlayClock clock = audioOutClock();
    while (engineNextProbe(app->engine, &probe)) {
        // The sample's time by the clock of what's been heard, less when the finger was read.
        int64_t frames = (int64_t)probe.frame - (int64_t)clock.frame;
        int64_t out_ns = (int64_t)clock.tick_ns + frames * 1000000000 / AUDIO_OUT_RATE;
        int64_t us = (out_ns - (int64_t)probe.sent) / 1000;
        if (clock.tick_ns == 0 || us < 0 || us > LATENCY_MAX_US)
            continue;
        app->keys_latency_us[app->keys_latency_next] = (int)us;
        app->keys_latency_next = (app->keys_latency_next + 1) % KEYS_LATENCIES;
        if (app->keys_latency_count < KEYS_LATENCIES)
            app->keys_latency_count++;
    }
}

static int byValue(const void *a, const void *b)
{
    return (*(const int *)a > *(const int *)b) - (*(const int *)a < *(const int *)b);
}

void appKeysLatencyValue(const App *app, char *out, size_t size)
{
    int n = app->keys_latency_count, sorted[KEYS_LATENCIES];
    if (n == 0) {
        snprintf(out, size, "%s", T("Play the Piano or the Pads first"));
        return;
    }
    for (int i = 0; i < n; i++)
        sorted[i] = app->keys_latency_us[i];
    qsort(sorted, (size_t)n, sizeof(int), byValue);
    snprintf(out, size, T("%.1f ms (median of %d)"), sorted[n / 2] / 1000.0, n);
}
