// SPDX-License-Identifier: MIT
// The Tones tab: the note chosen, its sound, and the instrument's strings.
#include <string.h>

#include "app.h"
#include "buttons.h"
#include "drone.h"

#define OCTAVE 12
#define HARDLY_HZ 100.0     // Under this the console's speaker hardly gave a pure tone,
#define FAINT_HZ 450.0      // and under this it was said to be faint.

static void send(App *app, EngineCommand c)
{
    engineSend(app->engine, ENGINE_FROM_APP, &c);
}

Tuning appTuning(const App *app)
{
    return instrumentTuning(app->config.instrument, &app->config.custom);
}

int appToneString(const App *app)
{
    Tuning t = appTuning(app);
    int chosen = app->tone_string;
    if (chosen >= 0 && chosen < t.count && t.notes[chosen] == app->config.tone_note)
        return chosen;
    for (int i = 0; i < t.count; i++)
        if (t.notes[i] == app->config.tone_note)
            return i;
    return -1;
}

int appToneWaveNow(const App *app)
{
    static const int WAVES[TONE_SOUND_COUNT] = {WAVE_BLEND, WAVE_SINE, WAVE_TRIANGLE, WAVE_FULL, WAVE_FORK};
    const Config *c = &app->config;
    return c->tone_sound >= 0 && c->tone_sound < TONE_SOUND_COUNT ? WAVES[c->tone_sound] : WAVE_SINE;
}

ToneReach appToneReach(const App *app)
{
    const Config *c = &app->config;
    double hz = tuningHz(c->tone_note, c->a4, c->calibration);
    int wave = appToneWaveNow(app);
    if (wave == WAVE_FULL || wave == WAVE_BLEND || hz >= FAINT_HZ)
        return REACH_HEARD;
    return hz < HARDLY_HZ ? REACH_HARDLY : REACH_FAINT;
}

// Each note of the drone as type (on, or after a count-in); the ids it doesn't use, off.
static void sendDrone(App *app, EngineCommandType type)
{
    const Config *c = &app->config;
    int notes[DRONE_NOTES_MAX];
    int count = droneNotes(c->tone_chord, c->tone_note, notes);
    for (int i = 0; i < DRONE_NOTES_MAX; i++) {
        if (i >= count) {
            send(app, (EngineCommand){.type = ENGINE_TONE_OFF, .id = TONE_ID + i});
            continue;
        }
        send(app, (EngineCommand){.type = type, .id = TONE_ID + i, .kind = appToneWaveNow(app),
                                  .value = (float)tuningHz(notes[i], c->a4, c->calibration),
                                  .level = droneLevel(count)});
    }
}

void appToneSync(App *app)
{
    if (app->tone_on)
        sendDrone(app, ENGINE_TONE_ON);
}

void appToneStop(App *app)
{
    app->tone_on = false;
    for (int i = 0; i < DRONE_NOTES_MAX; i++)
        send(app, (EngineCommand){.type = ENGINE_TONE_OFF, .id = TONE_ID + i});
}

void appToneChord(App *app, int delta, uint64_t now_ns)
{
    app->config.tone_chord = (app->config.tone_chord + delta % DRONE_CHORDS + DRONE_CHORDS) % DRONE_CHORDS;
    appToneSync(app);
    appChanged(app, now_ns);
}

void appToneToggle(App *app)
{
    if (app->tone_on) {
        appToneStop(app);
        return;
    }
    app->tone_on = true;
    // With a count-in, a bar of the metronome first; the engine starts the drone at its end.
    sendDrone(app, app->config.count_in ? ENGINE_TONE_COUNT_IN : ENGINE_TONE_ON);
}

void appToneSetNote(App *app, int note, uint64_t now_ns)
{
    note = tuningClampNote(note);
    if (note == app->config.tone_note)
        return;
    app->config.tone_note = note;
    appToneSync(app);
    appChanged(app, now_ns);
}

void appToneSound(App *app, int delta, uint64_t now_ns)
{
    app->config.tone_sound = (app->config.tone_sound + delta + TONE_SOUND_COUNT) % TONE_SOUND_COUNT;
    appToneSync(app);
    appChanged(app, now_ns);
}

void appSetA4(App *app, int a4, uint64_t now_ns)
{
    a4 = a4 < TUNING_A4_MIN ? TUNING_A4_MIN : a4 > TUNING_A4_MAX ? TUNING_A4_MAX : a4;
    if (a4 == app->config.a4)
        return;
    app->config.a4 = a4;
    appToneSync(app);
    appChanged(app, now_ns);
}

void appSetInstrument(App *app, int delta, uint64_t now_ns)
{
    app->config.instrument = (app->config.instrument + delta + INSTRUMENT_COUNT) % INSTRUMENT_COUNT;
    app->tuner_string = TUNER_AUTO;
    Tuning t = appTuning(app);
    if (t.count > 0 && appToneString(app) < 0)
        appToneSetString(app, 0, now_ns);
    appChanged(app, now_ns);
}

bool appCustomNote(App *app, int delta, uint64_t now_ns)
{
    int string = appToneString(app);
    if (app->config.instrument != INSTRUMENT_CUSTOM || string < 0)
        return false;
    int note = tuningClampNote(app->config.custom.notes[string] + delta);
    app->config.custom.notes[string] = note;
    app->tone_string = string;
    appToneSetNote(app, note, now_ns);
    return true;
}

void appToneSetString(App *app, int string, uint64_t now_ns)
{
    Tuning t = appTuning(app);
    if (string < 0 || string >= t.count)
        return;
    app->tone_string = string;
    appToneSetNote(app, t.notes[string], now_ns);
}

bool appTonesHas(const App *app, TonesControl control)
{
    switch (control) {
    case TONES_STRINGS: return appTuning(app).count > 0;
    case TONES_STRING_NOTE: return app->config.instrument == INSTRUMENT_CUSTOM && appToneString(app) >= 0;
    default: return true;
    }
}

static void moveFocus(App *app, int delta)
{
    int at = (int)app->tones_focus;
    do
        at = (at + delta + TONES_CONTROLS) % TONES_CONTROLS;
    while (!appTonesHas(app, (TonesControl)at));
    app->tones_focus = (TonesControl)at;
}

static void stepString(App *app, int delta, uint64_t now_ns)
{
    int count = appTuning(app).count, string = appToneString(app);
    if (count > 0)
        appToneSetString(app, string < 0 ? (delta > 0 ? 0 : count - 1) : (string + delta + count) % count, now_ns);
}

static void stepOctave(App *app, int delta, uint64_t now_ns)
{
    int note = app->config.tone_note + delta * OCTAVE;
    if (note == tuningClampNote(note))
        appToneSetNote(app, note, now_ns);
}

// Left and right on the control with the ring.
static void change(App *app, int delta, uint64_t now_ns)
{
    switch (app->tones_focus) {
    case TONES_INSTRUMENT: appSetInstrument(app, delta, now_ns); break;
    case TONES_STRINGS: stepString(app, delta, now_ns); break;
    case TONES_STRING_NOTE: appCustomNote(app, delta, now_ns); break;
    case TONES_OCTAVE: stepOctave(app, delta, now_ns); break;
    case TONES_SOUND: appToneSound(app, delta, now_ns); break;
    case TONES_CHORD: appToneChord(app, delta, now_ns); break;
    case TONES_A4: appSetA4(app, app->config.a4 + delta, now_ns); break;
    default: appToneSetNote(app, app->config.tone_note + delta, now_ns); break;
    }
}

void appTonesButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (!appTonesHas(app, app->tones_focus))  // The instrument changed.
        app->tones_focus = TONES_NOTE;
    if (pressed & BUTTONS_UP)
        moveFocus(app, -1);
    if (pressed & BUTTONS_DOWN)
        moveFocus(app, 1);
    if (pressed & HidNpadButton_B)
        app->tones_focus = TONES_NOTE;
    if (pressed & BUTTONS_RIGHT)
        change(app, 1, now_ns);
    if (pressed & BUTTONS_LEFT)
        change(app, -1, now_ns);
    if (pressed & HidNpadButton_A)
        appToneToggle(app);
    if (pressed & HidNpadButton_X)
        appSetInstrument(app, 1, now_ns);
    if (pressed & HidNpadButton_Y)
        appToneSound(app, 1, now_ns);
    if (pressed & HidNpadButton_L)
        appSetA4(app, app->config.a4 - 1, now_ns);
    if (pressed & HidNpadButton_R)
        appSetA4(app, app->config.a4 + 1, now_ns);
}
