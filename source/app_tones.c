// SPDX-License-Identifier: MIT
// The Tones tab: the note chosen, its sound, and the instrument's strings.
#include <string.h>

#include "app.h"
#include "buttons.h"

#define OCTAVE 12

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

void appToneSync(App *app)
{
    const Config *c = &app->config;
    if (app->tone_on)
        send(app, (EngineCommand){.type = ENGINE_TONE_ON, .id = TONE_ID, .kind = c->tone_wave,
                                  .value = (float)tuningHz(c->tone_note, c->a4, c->calibration)});
}

void appToneStop(App *app)
{
    app->tone_on = false;
    send(app, (EngineCommand){.type = ENGINE_TONE_OFF, .id = TONE_ID});
}

void appToneToggle(App *app)
{
    if (app->tone_on) {
        appToneStop(app);
        return;
    }
    app->tone_on = true;
    appToneSync(app);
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

void appToneWave(App *app, int delta, uint64_t now_ns)
{
    app->config.tone_wave = (app->config.tone_wave + delta + WAVE_COUNT) % WAVE_COUNT;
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

// Up and down: the next note, or the next of the instrument's strings. From a
// note that isn't a string's, the first or the last one.
static void step(App *app, int delta, uint64_t now_ns)
{
    Tuning t = appTuning(app);
    int string = appToneString(app);
    if (t.count == 0)
        appToneSetNote(app, app->config.tone_note + delta, now_ns);
    else if (string < 0)
        appToneSetString(app, delta > 0 ? 0 : t.count - 1, now_ns);
    else
        appToneSetString(app, (string + delta + t.count) % t.count, now_ns);
}

// Left and right: an octave, or a semitone of My tuning's string.
static void across(App *app, int delta, uint64_t now_ns)
{
    if (appCustomNote(app, delta, now_ns))
        return;
    int note = app->config.tone_note + delta * OCTAVE;
    if (note == tuningClampNote(note))
        appToneSetNote(app, note, now_ns);
}

void appTonesButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & BUTTONS_UP)
        step(app, 1, now_ns);
    if (pressed & BUTTONS_DOWN)
        step(app, -1, now_ns);
    if (pressed & BUTTONS_RIGHT)
        across(app, 1, now_ns);
    if (pressed & BUTTONS_LEFT)
        across(app, -1, now_ns);
    if (pressed & HidNpadButton_A)
        appToneToggle(app);
    if (pressed & HidNpadButton_X)
        appSetInstrument(app, 1, now_ns);
    if (pressed & HidNpadButton_Y)
        appToneWave(app, 1, now_ns);
    if (pressed & HidNpadButton_L)
        appSetA4(app, app->config.a4 - 1, now_ns);
    if (pressed & HidNpadButton_R)
        appSetA4(app, app->config.a4 + 1, now_ns);
}
