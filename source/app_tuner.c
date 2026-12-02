// SPDX-License-Identifier: MIT
// The Tuner tab: when the microphone is open, and what was heard. It's open
// only here, with no panel over it and KaiJam in front, after its notice was
// accepted; anything else closes it.
#include <math.h>

#include "app.h"
#include "buttons.h"
#include "lang.h"

#define STRING_REACH 150.0  // Cents from a string that a note is still taken for it, with none chosen.
#define LOWEST_REACH 350.0  // Cents under the lowest string that are still looked for, with none chosen.

static bool mayListen(const App *app)
{
    return app->view == VIEW_TUNER && app->overlay == OVERLAY_NONE && app->in_focus && app->config.mic_asked &&
           !app->mic_failed && !app->quit;
}

static float target(const App *app)
{
    Tuning t = appTuning(app);
    if (app->tuner_string < 0 || app->tuner_string >= t.count)
        return 0.0f;
    return (float)tuningHz(t.notes[app->tuner_string], app->config.a4, app->config.calibration);
}

// Under the lowest string, what's heard is two strings together, not a note (0: the chromatic tuner's, any).
static float lowest(const App *app)
{
    Tuning t = appTuning(app);
    double low = 0;
    for (int i = 0; i < t.count; i++) {
        double hz = tuningHz(t.notes[i], app->config.a4, app->config.calibration);
        low = i == 0 || hz < low ? hz : low;
    }
    return (float)(low * pow(2.0, -LOWEST_REACH / 1200));
}

void appTunerClose(App *app)
{
    app->tuner_since_ns = 0;
    app->reading = (TunerReading){0};
    app->frozen = false;
    MicStatus status = micStatus();
    if (!status.open)
        return;
    app->mic_last = status;
    micClose();
    app->last_frame_ns = 0;
}

static void open(App *app, uint64_t now_ns)
{
    bool ok = micOpen(app->tuner);
    app->last_frame_ns = 0;  // However long that took, it isn't a pause (appUpdate).
    if (ok)
        return;
    app->mic_failed = true;
    app->mic_last = micStatus();
    appNotify(app, NOTICE_ERROR, T("The microphone couldn't be opened."), now_ns);
}

void appTunerUpdate(App *app, uint64_t now_ns)
{
    if (!mayListen(app)) {
        appTunerClose(app);
        return;
    }
    if (!app->tuner_since_ns)
        app->tuner_since_ns = now_ns;
    MicStatus status = micStatus();
    if (!status.open && now_ns - app->tuner_since_ns >= MIC_SETTLE_NS)
        open(app, now_ns);
    if (status.open && status.failed) {
        appTunerClose(app);
        app->mic_failed = true;
        appNotify(app, NOTICE_ERROR, T("The microphone stopped."), now_ns);
        return;
    }
    tunerSetTarget(app->tuner, target(app));
    tunerSetLowest(app->tuner, lowest(app));
    TunerReading r;
    while (tunerNext(app->tuner, &r))
        if (!app->frozen && r.target_hz == target(app))
            app->reading = r;
}

void appTunerAction(App *app, uint64_t now_ns)
{
    if (!app->config.mic_asked) {
        app->overlay = OVERLAY_MIC;
        app->menu_cursor = MIC_ACCEPT;
    } else if (app->mic_failed) {
        app->mic_failed = false;
        app->tuner_since_ns = now_ns;
    } else if (app->frozen || app->reading.hz > 0) {
        app->frozen = !app->frozen;
    }
}

void appTunerSetString(App *app, int string)
{
    Tuning t = appTuning(app);
    app->tuner_string = string >= 0 && string < t.count ? string : TUNER_AUTO;
    app->reading = (TunerReading){0};
    app->frozen = false;
}

static void changeInstrument(App *app, int delta, uint64_t now_ns)
{
    appSetInstrument(app, delta, now_ns);
    appTunerSetString(app, TUNER_AUTO);
}

// Auto, then each string, and Auto again.
static void stepString(App *app, int delta)
{
    int count = appTuning(app).count, at = app->tuner_string + 1;  // 0: Auto.
    if (count > 0)
        appTunerSetString(app, (at + delta + count + 1) % (count + 1) - 1);
}

void appTunerButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (appTuning(app).count == 0)
        app->tuner_focus = TUNER_INSTRUMENT;
    else if (pressed & (BUTTONS_UP | BUTTONS_DOWN))
        app->tuner_focus = app->tuner_focus == TUNER_STRINGS ? TUNER_INSTRUMENT : TUNER_STRINGS;
    if (pressed & HidNpadButton_A)
        appTunerAction(app, now_ns);
    if (pressed & HidNpadButton_X)
        changeInstrument(app, 1, now_ns);
    int delta = (pressed & BUTTONS_RIGHT) ? 1 : (pressed & BUTTONS_LEFT) ? -1 : 0;
    if (delta && app->tuner_focus == TUNER_INSTRUMENT)
        changeInstrument(app, delta, now_ns);
    else if (delta)
        stepString(app, delta);
}

void appTunerChooseNotice(App *app, int item, uint64_t now_ns)
{
    app->overlay = OVERLAY_NONE;
    app->mic_declined = item != MIC_ACCEPT;
    if (item != MIC_ACCEPT)
        return;
    app->config.mic_asked = true;
    appChanged(app, now_ns);
}

int appTunerNote(const App *app, double *cents, int *string)
{
    const Config *c = &app->config;
    const TunerReading *r = &app->reading;
    Tuning t = appTuning(app);
    *cents = 0;
    *string = -1;
    if (!(r->hz > 0))
        return -1;
    if (t.count == 0)
        return tuningNearest(r->hz, c->a4, c->calibration, cents);
    if (app->tuner_string >= 0 && app->tuner_string < t.count) {
        Tuning one = {1, {t.notes[app->tuner_string]}};
        if (tuningNearestString(&one, r->hz, c->a4, c->calibration, TUNER_REACH_CENTS + 20, cents) == 0)
            *string = app->tuner_string;
    } else {
        *string = tuningNearestString(&t, r->hz, c->a4, c->calibration, STRING_REACH, cents);
    }
    return *string >= 0 ? t.notes[*string] : -1;
}
