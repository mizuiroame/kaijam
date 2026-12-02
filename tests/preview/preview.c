// Renders KaiJam's screens on the host and checks every touch target: it must
// be reachable (not covered by another one) and a tap on it must do
// something. Then flows: each control by button and by touch does the same.
// Texts that don't fit are found too. Problems make the program fail.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "app.h"
#include "buttons.h"
#include "font.h"
#include "gfx.h"
#include "lang.h"
#include "languages.h"
#include "settings.h"
#include "synth.h"
#include "stubs.h"
#include "ui.h"
#include "ui_hit.h"

#define CONFIG "/tmp/kaijam_preview"
#define MS 1000000ull

static int g_problems, g_targets, g_flows;
static uint32_t g_pixels[GFX_FB_WIDTH * GFX_FB_HEIGHT];
static Engine g_engine;
static Tuner g_tuner;
static App g_app;
static uint64_t g_now = 1000 * MS;

static void problem(const char *kind, const char *name, const char *what)
{
    printf("%s: %s: %s\n", kind, name, what);
    g_problems++;
}

static void expect(bool ok, const char *what)
{
    g_flows++;
    if (!ok)
        problem("FLOW", what, "no");
}

static bool writePpm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    fprintf(f, "P6\n%d %d\n255\n", GFX_FB_WIDTH, GFX_FB_HEIGHT);
    for (int i = 0; i < GFX_FB_WIDTH * GFX_FB_HEIGHT; i++) {
        uint32_t p = g_pixels[i];
        unsigned char rgb[3] = {p & 0xFF, (p >> 8) & 0xFF, (p >> 16) & 0xFF};
        fwrite(rgb, 1, 3, f);
    }
    return fclose(f) == 0;
}

// A point of the region that a tap reaches. False if it's all covered.
static bool reachablePoint(int index, int *px, int *py)
{
    const HitRegion *r = uiHitAt(index);
    for (int gy = 1; gy < 8; gy++)
        for (int gx = 1; gx < 8; gx++) {
            int x = r->x + r->w * gx / 8, y = r->y + r->h * gy / 8;
            if (uiHitFind(x, y) == r) {
                *px = x;
                *py = y;
                return true;
            }
        }
    return false;
}

// What a tap may change, as bytes.
typedef struct {
    Config config;
    View view;
    Overlay overlay;
    int menu_cursor, settings_page, settings_cursor, accents_cursor, tuner_string;
    bool metro_on, tone_on, frozen, quit, mic_failed, declined;
    uint64_t tap, notices;
    unsigned update_serial;
    bool update_manual;
} Snapshot;

static Snapshot snapshot(const App *app)
{
    Snapshot s;
    memset(&s, 0, sizeof(s));
    s.config = app->config;
    s.view = app->view;
    s.overlay = app->overlay;
    s.menu_cursor = app->overlay == OVERLAY_NONE ? 0 : app->menu_cursor;
    s.settings_page = app->settings_page;
    s.settings_cursor = app->settings_cursor;
    s.accents_cursor = app->accents_cursor;
    s.tuner_string = app->tuner_string;
    s.metro_on = app->metro_on;
    s.tone_on = app->tone_on;
    s.frozen = app->frozen;
    s.quit = app->quit;
    s.mic_failed = app->mic_failed;
    s.declined = app->mic_declined;
    s.tap = app->tap.last_ns;
    s.update_serial = g_stub_update.serial;
    s.update_manual = app->update_manual;
    for (int i = 0; i < app->notices.count; i++)
        s.notices += app->notices.items[i].id + app->notices.items[i].length_ns;
    return s;
}

// A tap that rightly changes nothing: the tab or string shown, a value at its end, or a drag's place.
static bool mayDoNothing(const App *app, const HitRegion *r)
{
    switch (r->kind) {
    case HIT_BPM: return true;
    case HIT_TAB: return r->arg == (int)app->view;
    case HIT_NOTE: return r->arg == app->config.tone_note % 12;
    case HIT_TUNER_STRING: return r->arg == app->tuner_string;
    case HIT_SETTING: return settingsRowShown((SettingRow)r->arg) && r->arg == app->settings_cursor;
    case HIT_BPM_STEP: return metroClampBpm(app->config.bpm + r->arg) == app->config.bpm;
    default: return false;
    }
}

// Taps each target in a child process (so the app stays as it is).
static void checkTouch(const char *name)
{
    char what[128];
    for (int i = 0; i < uiHitCount(); i++) {
        const HitRegion *r = uiHitAt(i);
        int x, y;
        g_targets++;
        if (r->x < 0 || r->y < 0 || r->x + r->w > GFX_WIDTH || r->y + r->h > GFX_HEIGHT) {
            snprintf(what, sizeof(what), "target kind %d at %d,%d goes off the screen", r->kind, r->x, r->y);
            problem("TOUCH", name, what);
        }
        if (!reachablePoint(i, &x, &y)) {
            snprintf(what, sizeof(what), "target kind %d at %d,%d is covered by others", r->kind, r->x, r->y);
            problem("TOUCH", name, what);
            continue;
        }
        if (mayDoNothing(&g_app, r))
            continue;
        fflush(stdout);
        pid_t pid = fork();
        if (pid == 0) {
            Snapshot before = snapshot(&g_app);
            bool hit = appTap(&g_app, x, y, g_now);
            Snapshot after = snapshot(&g_app);
            _exit(hit && memcmp(&before, &after, sizeof(before)) != 0 ? 0 : 1);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            snprintf(what, sizeof(what), "a tap on kind %d (%d) at %d,%d does nothing", r->kind, r->arg, x, y);
            problem("TOUCH", name, what);
        }
    }
}

static void draw(void)
{
    gfxSetTarget(g_pixels, GFX_FB_WIDTH);
    uiDraw(&g_app, g_now);
    gfxSetTarget(NULL, 0);
}

static const char *g_dir;

static void render(const char *name)
{
    char path[512];
    int cuts = fontCutCount();
    draw();
    if (fontCutCount() != cuts)
        problem("CUT", name, fontLastCut());
    checkTouch(name);
    snprintf(path, sizeof(path), "%s/%s.ppm", g_dir, name);
    if (!writePpm(path))
        problem("FILE", path, "can't be written");
}

// Taps the target of this kind and arg on a frame drawn now. False if there's none.
static bool tap(HitKind kind, int arg)
{
    draw();
    for (int i = uiHitCount() - 1; i >= 0; i--) {
        const HitRegion *r = uiHitAt(i);
        int x, y;
        if (r->kind == kind && r->arg == arg && reachablePoint(i, &x, &y))
            return appTap(&g_app, x, y, g_now);
    }
    return false;
}

static void press(uint64_t buttons)
{
    appHandleButtons(&g_app, buttons, g_now);
}

static void frame(uint64_t ms)
{
    g_now += ms * MS;
    static int16_t sound[480 * 2];
    engineRender(&g_engine, sound, 480);
    appUpdate(&g_app, g_now);
}

static void frames(int count)
{
    for (int i = 0; i < count; i++)
        frame(16);
}

// The same change by touch and by button.
static void sameBoth(const char *what, HitKind kind, int arg, uint64_t button)
{
    Config saved = g_app.config;
    expect(tap(kind, arg), what);
    Config touched = g_app.config;
    expect(memcmp(&touched, &saved, sizeof(saved)) != 0, what);
    g_app.config = saved;
    press(button);
    expect(memcmp(&touched, &g_app.config, sizeof(saved)) == 0, what);
    g_app.config = saved;
    frame(16);  // The engine takes its commands, as it does every 10 ms.
}

// The rule of every control with arrows left and right: after a touch puts the
// ring on it, right does what its right half does, and left its left half.
static void arrows(const char *what, HitKind kind)
{
    sameBoth(what, kind, 1, HidNpadButton_Right);
    sameBoth(what, kind, -1, HidNpadButton_Left);
}

// Up and down only move the ring: they go all around and change nothing.
static void ringOnly(const char *what, const void *focus, size_t size, int controls)
{
    unsigned char start[8];
    memcpy(start, focus, size);
    Config saved = g_app.config;
    for (int way = 0; way < 2; way++) {
        for (int i = 0; i < controls; i++) {
            unsigned char before[8];
            memcpy(before, focus, size);
            press(way ? HidNpadButton_Up : HidNpadButton_Down);
            expect(memcmp(before, focus, size) != 0, what);
        }
        expect(memcmp(start, focus, size) == 0, what);
    }
    expect(memcmp(&saved, &g_app.config, sizeof(saved)) == 0, what);
}

static void metronomeScenes(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    expect(g_app.metro_focus == METRO_TEMPO, "the tempo has the ring first");
    render("metronome");
    arrows("bpm by 1", HIT_BPM_STEP);
    int bpm = g_app.config.bpm;
    press(HidNpadButton_StickRRight);
    expect(g_app.config.bpm == bpm + 1, "the right stick's right does as the d-pad's");
    press(HidNpadButton_StickRLeft);
    expect(g_app.config.bpm == bpm, "and its left");
    sameBoth("bpm + 10", HIT_BPM_STEP, 10, HidNpadButton_R);
    sameBoth("bpm - 10", HIT_BPM_STEP, -10, HidNpadButton_L);
    arrows("beats in the bar", HIT_BAR_BEATS);
    arrows("the beat's note", HIT_BAR_UNIT);
    arrows("usual time signatures", HIT_BAR_PRESET);
    arrows("subdivision", HIT_SUBDIVISION);
    g_app.metro_focus = METRO_TEMPO;
    ringOnly("the metronome's ring", &g_app.metro_focus, sizeof(g_app.metro_focus), METRO_CONTROLS);
    expect(tap(HIT_METRO_PLAY, 0) && g_app.metro_on, "a tap starts it");
    press(HidNpadButton_A);
    expect(!g_app.metro_on, "A stops it");
    press(HidNpadButton_Minus);
    expect(g_app.metro_on, "- starts it");
    frames(4);
    expect(atomic_load(&g_engine.metro_running), "the engine plays");
    frames(260);  // 2.5 s of sound (a frame renders 10 ms): a bar of 4/4 at 120 is two.
    expect(g_app.metro_bars == 2 && g_now - g_app.metro_started_ns > 2000 * MS, "the practice counter counts bars");
    g_stub_clock.frame = atomic_load(&g_engine.frame) - 480 * 3;
    g_stub_clock.tick_ns = g_now;
    render("metronome_playing");
}

static void accentsFlow(void)
{
    press(HidNpadButton_Down);
    press(HidNpadButton_Right);
    expect(g_app.metro_focus == METRO_ACCENTS && g_app.accents_cursor == 1, "down and right go to the second beat");
    render("metronome_accents");
    Config saved = g_app.config;
    press(HidNpadButton_A);
    Config by_button = g_app.config;
    expect(memcmp(&saved, &by_button, sizeof(saved)) != 0 && g_app.metro_on, "A changes its accent, and it goes on");
    g_app.config = saved;
    expect(tap(HIT_BEAT, 1) && memcmp(&by_button, &g_app.config, sizeof(saved)) == 0, "a tap does the same");
    g_app.config = saved;
    press(HidNpadButton_B);
    expect(g_app.metro_focus == METRO_TEMPO, "B goes back to the tempo");
    g_app.config.beats = 16;  // The longest.
    g_app.config.beat_unit = 16;
    g_app.config.subdivision = 4;
    g_app.config.bpm = 300;
    render("metronome_16_16");
    g_app.config.beats = 7;
    g_app.config.beat_unit = 8;
    g_app.metro_focus = METRO_SUBDIVISION;
    render("metronome_7_8");
    press(HidNpadButton_X);
    expect(g_app.metro_focus == METRO_NUMERATOR, "X goes to the time signature");
    render("metronome_signature");
    press(HidNpadButton_X);
    expect(g_app.metro_focus == METRO_TEMPO, "and back to the tempo");
    g_app.config = saved;
    press(HidNpadButton_A);
    expect(!g_app.metro_on, "stopped again");
}

static void tapTempoFlow(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    for (int by_button = 0; by_button < 2; by_button++) {
        tapReset(&g_app.tap);
        for (int i = 0; i < 5; i++) {
            if (by_button)
                press(HidNpadButton_Y);
            else
                expect(tap(HIT_TAP_TEMPO, 0), "the Tap button");
            g_now += 600 * MS;
        }
        expect(g_app.config.bpm == 100, "taps 0.6 s apart are 100 bpm");
        g_app.config.bpm = 120;
    }
    // Dragging the number to the right raises it.
    draw();
    appHandleTouch(&g_app, true, 360, 200, g_now);
    appHandleTouch(&g_app, true, 400, 200, g_now += 16 * MS);
    appHandleTouch(&g_app, true, 440, 200, g_now += 16 * MS);
    appHandleTouch(&g_app, false, 0, 0, g_now += 16 * MS);
    expect(g_app.config.bpm == 140, "80 pixels to the right are 20 more beats per minute");
    g_app.config.bpm = 120;
}

static void tonesScenes(void)
{
    press(HidNpadButton_ZR);
    expect(g_app.view == VIEW_TONES, "ZR goes to Tones");
    g_app.config.instrument = INSTRUMENT_CHROMATIC;
    render("tones_chromatic");
    arrows("octave", HIT_OCTAVE);
    arrows("note", HIT_NOTE_STEP);
    sameBoth("the next note of the wheel", HIT_NOTE, 10, HidNpadButton_Right);
    arrows("sound", HIT_WAVE);
    arrows("A4", HIT_A4);
    arrows("instrument", HIT_INSTRUMENT);
    sameBoth("sound, its own button", HIT_WAVE, 1, HidNpadButton_Y);
    g_app.tones_focus = TONES_NOTE;
    ringOnly("the tones' ring, every note", &g_app.tones_focus, sizeof(g_app.tones_focus), TONES_CONTROLS - 2);
    sameBoth("A4 up", HIT_A4, 1, HidNpadButton_R);
    sameBoth("A4 down", HIT_A4, -1, HidNpadButton_L);
    sameBoth("instrument", HIT_INSTRUMENT, 1, HidNpadButton_X);
    expect(tap(HIT_TONE_PLAY, 0) && g_app.tone_on, "a tap in the wheel's middle plays");
    frames(2);
    expect(atomic_load(&g_engine.voices_on) == 1, "the engine plays it");
    render("tones_playing");
    press(HidNpadButton_A);
    expect(!g_app.tone_on, "A stops it");
    g_app.config.instrument = INSTRUMENT_GUITAR;
    appToneSetString(&g_app, 0, g_now);
    render("tones_guitar");
    g_app.tones_focus = TONES_NOTE;
    ringOnly("the tones' ring, guitar", &g_app.tones_focus, sizeof(g_app.tones_focus), TONES_CONTROLS - 1);
    expect(appToneWaveNow(&g_app) == WAVE_BLEND && appToneReach(&g_app) == REACH_HEARD, "Automatic on E2");
    g_app.config.tone_sound = TONE_PURE;
    expect(appToneWaveNow(&g_app) == WAVE_SINE && appToneReach(&g_app) == REACH_HARDLY, "Pure stays pure, and it's said");
    render("tones_low_pure");
    g_app.config.tone_note = 48;
    expect(appToneReach(&g_app) == REACH_FAINT, "C3 isn't that low");
    render("tones_faint_pure");
    g_app.config.tone_note = 72;
    expect(appToneReach(&g_app) == REACH_HEARD, "C5 is heard");
    g_app.config.tone_sound = TONE_AUTO;
    g_app.config.tone_note = 40;
    expect(tap(HIT_STRING, 2) && g_app.tone_on && g_app.config.tone_note == 50, "a tap on a string plays it");
    expect(tap(HIT_STRING, 2) && !g_app.tone_on, "and stops it");
    press(HidNpadButton_Right);
    expect(g_app.tones_focus == TONES_STRINGS && g_app.config.tone_note == 55, "right is the next string");
    g_app.config.instrument = INSTRUMENT_CUSTOM;
    appToneSetString(&g_app, 1, g_now);
    render("tones_custom");
    arrows("the string's note", HIT_CUSTOM_NOTE);
    g_app.tones_focus = TONES_NOTE;
    ringOnly("the tones' ring, my tuning", &g_app.tones_focus, sizeof(g_app.tones_focus), TONES_CONTROLS);
    g_app.config.custom = (Tuning){8, {40, 45, 50, 55, 59, 64, 64, 64}};
    expect(tap(HIT_STRING, 6) && appToneString(&g_app) == 6, "of two strings alike, the one tapped");
    press(HidNpadButton_Down);
    press(HidNpadButton_Right);
    expect(g_app.config.custom.notes[6] == 65 && g_app.config.custom.notes[5] == 64, "it's the one changed");
    render("tones_custom_8");
    appToneStop(&g_app);
    g_app.config.custom = instrumentTuning(INSTRUMENT_GUITAR, NULL);
    g_app.config.instrument = INSTRUMENT_GUITAR;
    g_app.config.note_names = NOTES_SOLFEGE;
    appToneSetString(&g_app, 5, g_now);
    render("tones_solfege");
    g_app.config.note_names = NOTES_LETTERS;
}

// What sounds is what the screen says, after any buttons and touches: one
// held voice, its wave and its frequency, and as loud as a tone must be.
static void toneAgrees(const char *what, int step)
{
    const Voice *held = NULL;
    int count = 0;
    for (int i = 0; i < ENGINE_VOICES; i++) {
        const Voice *v = &g_engine.voices[i];
        if (v->type == VOICE_TONE && !v->releasing) {
            held = v;
            count++;
        }
    }
    double hz = tuningHz(g_app.config.tone_note, g_app.config.a4, g_app.config.calibration);
    bool right = count == (g_app.tone_on ? 1 : 0);
    if (right && held)
        right = held->wave == appToneWaveNow(&g_app) && fabs(held->step_to * ENGINE_RATE / hz - 1) < 1e-5;
    char text[96];
    snprintf(text, sizeof(text), "%s, step %d, note %d", what, step, g_app.config.tone_note);
    expect(right, text);
}

static void toneFuzz(void)
{
    static const uint64_t BUTTONS[] = {HidNpadButton_Up, HidNpadButton_Down, HidNpadButton_Left, HidNpadButton_Right,
                                       HidNpadButton_A, HidNpadButton_X, HidNpadButton_Y, HidNpadButton_L,
                                       HidNpadButton_R, HidNpadButton_Minus};
    appSetView(&g_app, VIEW_TONES, g_now);
    for (int step = 0; step < 4000; step++) {
        if (rand() % 2) {
            press(BUTTONS[rand() % 10]);
        } else {
            static const HitKind KINDS[] = {HIT_NOTE, HIT_OCTAVE, HIT_STRING, HIT_TONE_PLAY, HIT_WAVE, HIT_INSTRUMENT};
            if (step % 20 == 0)
                draw();
            int kind = KINDS[rand() % 6];
            for (int i = rand() % (uiHitCount() + 1); i < uiHitCount(); i++) {
                const HitRegion *r = uiHitAt(i);
                if (r->kind == (HitKind)kind) {
                    appTap(&g_app, r->x + r->w / 2, r->y + r->h / 2, g_now);
                    break;
                }
            }
        }
        frame(16);
        toneAgrees("buttons and touches", step);
    }
    if (g_app.metro_on)
        press(HidNpadButton_Minus);
    if (g_app.tone_on)
        appToneStop(&g_app);
    char language[CONFIG_LANGUAGE_MAX];  // The one drawn in stays.
    snprintf(language, sizeof(language), "%s", g_app.config.language);
    configDefaults(&g_app.config);
    snprintf(g_app.config.language, sizeof(g_app.config.language), "%s", language);
    snprintf(g_app.config.language_name, sizeof(g_app.config.language_name), "%s", langName());
}

static void reading(PluckState state, float hz, bool overtones)
{
    Tuning t = appTuning(&g_app);
    float target = g_app.tuner_string >= 0
                       ? (float)tuningHz(t.notes[g_app.tuner_string], g_app.config.a4, g_app.config.calibration)
                       : 0;
    TunerReading r = {state, hz, 1.2f, -32.0f, overtones, target};
    spscPush(&g_tuner.readings, &r);
    frame(16);
}

static void micPrivacyFlow(void)
{
    g_app.tone_on = true;
    press(HidNpadButton_ZR);
    expect(g_app.view == VIEW_TUNER && g_app.overlay == OVERLAY_MIC, "the first time, the Tuner asks");
    expect(!g_app.tone_on, "the tone stops in the Tuner");
    frames(60);
    expect(g_stub_mic_opens == 0, "the microphone stays closed while it asks");
    render("tuner_notice");
    press(HidNpadButton_B);
    frames(60);
    expect(g_app.overlay == OVERLAY_NONE && g_stub_mic_opens == 0, "not now: it stays closed");
    render("tuner_declined");
    expect(tap(HIT_TUNER_ACTION, 0) && g_app.overlay == OVERLAY_MIC, "a tap on Listen asks again");
    press(HidNpadButton_B);
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_MIC, "A too");
    expect(tap(HIT_MENU_ITEM, MIC_ACCEPT) && g_app.config.mic_asked, "a tap accepts");
    frames(10);
    expect(g_stub_mic_opens == 0, "it waits a moment, in case the tab is only passed by");
    frames(30);
    expect(g_stub_mic_opens == 1 && g_stub_mic.open, "then it opens");
    press(HidNpadButton_Plus);
    frame(16);
    expect(!g_stub_mic.open && g_stub_mic_closes == 1, "the menu closes it");
    press(HidNpadButton_B);
    frames(40);
    expect(g_stub_mic.open, "and it opens again after");
    g_app.in_focus = false;
    frame(16);
    expect(!g_stub_mic.open, "out of focus, it's closed");
    g_app.in_focus = true;
    frames(40);
    frame(5000);
    expect(!g_stub_mic.open, "after a pause (HOME, sleep), it's closed at once");
    frames(40);
    press(HidNpadButton_ZR);
    frame(16);
    expect(g_app.view == VIEW_METRONOME && !g_stub_mic.open, "leaving the tab closes it");
    press(HidNpadButton_ZL);
    frames(40);
    expect(g_stub_mic.open && g_app.overlay == OVERLAY_NONE, "it doesn't ask again");
}

static void tunerReadings(void)
{
    frames(2);
    render("tuner_waiting");
    reading(PLUCK_LISTENING, 0, false);
    render("tuner_listening");
    reading(PLUCK_STEADY, 110.4f, false);
    render("tuner_high");
    expect(tap(HIT_TUNER_ACTION, 0) && g_app.frozen, "a tap freezes it");
    reading(PLUCK_STEADY, 147.0f, false);
    expect(g_app.reading.hz < 111, "frozen, it keeps what it had");
    render("tuner_frozen");
    press(HidNpadButton_A);
    expect(!g_app.frozen, "A goes on");
    reading(PLUCK_STEADY, 110.02f, false);
    render("tuner_in_tune");
    reading(PLUCK_HELD, 109.0f, false);
    render("tuner_held");
    reading(PLUCK_STEADY, 520.0f, false);
    render("tuner_no_string");
    reading(PLUCK_UNCLEAR, 0, false);
    render("tuner_unclear");
    press(HidNpadButton_Right);
    int by_button = g_app.tuner_string;
    expect(tap(HIT_TUNER_STRING, TUNER_AUTO) && g_app.tuner_string == TUNER_AUTO, "a tap on Auto");
    expect(tap(HIT_TUNER_STRING, 0) && g_app.tuner_string == by_button, "a tap on the first string, as right");
    reading(PLUCK_STEADY, 82.0f, true);
    render("tuner_overtones");
    reading(PLUCK_UNCLEAR, 0, false);
    render("tuner_string_unclear");
    press(HidNpadButton_Left);
    expect(g_app.tuner_string == TUNER_AUTO, "left is back to Auto");
    arrows("the tuner's instrument", HIT_INSTRUMENT);
    g_app.tuner_focus = TUNER_STRINGS;
    ringOnly("the tuner's ring", &g_app.tuner_focus, sizeof(g_app.tuner_focus), TUNER_CONTROLS);
    g_app.config.instrument = INSTRUMENT_CHROMATIC;
    g_app.tuner_string = TUNER_AUTO;
    reading(PLUCK_STEADY, 311.0f, false);
    render("tuner_chromatic");
    g_app.config.instrument = INSTRUMENT_CUSTOM;
    g_app.config.custom.count = 8;
    g_app.config.custom.notes[6] = g_app.config.custom.notes[7] = 66;
    render("tuner_custom_8");
    g_app.config.custom = instrumentTuning(INSTRUMENT_GUITAR, NULL);
    g_app.config.instrument = INSTRUMENT_GUITAR;
}

static void tunerFailures(void)
{
    press(HidNpadButton_Minus);
    frame(16);
    expect(g_app.metro_on, "- starts the metronome here too");
    render("tuner_metronome_on");
    press(HidNpadButton_Minus);
    g_stub_mic.failed = true;
    g_stub_mic.step = "capture";
    g_stub_mic.code = 0xABC;
    frame(16);
    expect(g_app.mic_failed && !g_stub_mic.open, "a microphone that stops is closed");
    render("tuner_failed");
    g_stub_mic_fails = true;
    expect(tap(HIT_TUNER_ACTION, 0) && !g_app.mic_failed, "a tap tries again");
    frames(40);
    expect(g_app.mic_failed, "it fails again, once");
    g_stub_mic_fails = false;
    press(HidNpadButton_A);
    frames(40);
    expect(g_stub_mic.open, "A tries again, and it opens");
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
}

static void settingsPage(SettingRow opener, SettingsPage page, const char *name)
{
    expect(tap(HIT_SETTING, opener) && g_app.settings_page == (int)page, name);
    render(name);
    SettingRow rows[SETTINGS_PAGE_MAX_ROWS];
    int count = settingsPageRows(page, rows);
    for (int i = 0; i < count; i++) {
        if (!settingsRowEditable(rows[i]))
            continue;
        Config saved = g_app.config;
        g_app.settings_cursor = rows[i];
        press(HidNpadButton_Right);
        Config by_button = g_app.config;
        g_app.config = saved;
        bool tapped = tap(HIT_SETTING_STEP, rows[i] * 2 + 1);
        expect(tapped && memcmp(&by_button, &g_app.config, sizeof(saved)) == 0, settingsRowLabel(rows[i]));
        g_app.config = saved;
        languageUse(g_app.config.language[0] ? g_app.config.language : "en");
    }
}

// One notice on screen, drawn, then none.
static void renderNotice(const char *name)
{
    g_now += NOTICE_SLIDE_NS;
    g_app.notice_count = noticeVisible(&g_app.notices, g_now, g_app.notice_views);
    render(name);
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
}

static bool updateSays(const char *english_format, const char *arg, int percent)
{
    char want[256], got[256];
    snprintf(want, sizeof(want), T(english_format), arg, percent);
    appSettingValue(&g_app, SETTING_UPDATE_NOW, got, sizeof(got));
    return strcmp(want, got) == 0;
}

// Settings > About > New version, in each state the update check can be in (updatefetch.h).
static void updateFlow(void)
{
    g_app.notices = (Notices){0};
    expect(g_stub_update.state == UPDATE_CHECKING, "it looked at the start (on, never asked before)");
    stubUpdateSet(UPDATE_IDLE, UPDATE_PLACE_LOOSE, "", NULL);
    g_app.settings_cursor = SETTING_UPDATE_NOW;
    expect(updateSays("This is %s: A looks now", KAIJAM_VERSION, 0), "nothing asked yet");
    render("settings_update");
    press(HidNpadButton_A);
    expect(g_stub_update.state == UPDATE_CHECKING && updateSays("Looking...", "", 0), "A looks now");
    frame(16);
    render("settings_update_looking");
    stubUpdateSet(UPDATE_FOUND, UPDATE_PLACE_LOOSE, "v9.0.0", NULL);
    frame(16);
    expect(!strcmp(g_app.config.update_tag, "v9.0.0") && g_app.notices.count == 1, "what it found is said and kept");
    renderNotice("settings_update_found");
    expect(tap(HIT_SETTING, SETTING_UPDATE_NOW) && g_stub_update.state == UPDATE_DOWNLOADING, "a tap installs it");
    g_stub_update.progress = 0.42f;
    expect(updateSays("Downloading %s... %d%%", "9.0.0", 42), "the download's progress");
    render("settings_update_downloading");
    stubUpdateSet(UPDATE_INSTALLED, UPDATE_PLACE_LOOSE, "v9.0.0", NULL);
    frame(16);
    expect(!g_app.config.update_tag[0], "installed: nothing newer is kept");
    renderNotice("settings_update_installed");
    stubUpdateSet(UPDATE_CHECK_FAILED, UPDATE_PLACE_LOOSE, NULL, T("GitHub couldn't be reached."));
    frame(16);
    expect(g_app.notices.count == 1, "asked with A: its failure is said");
    renderNotice("settings_update_failed");
    stubUpdateSet(UPDATE_FOUND, UPDATE_PLACE_BREWSTORE, "v9.0.0", NULL);
    frame(16);
    g_app.notices = (Notices){0};
    press(HidNpadButton_A);
    expect(g_stub_update.state == UPDATE_FOUND && g_app.notices.count == 1, "from Brewstore it only says so");
    g_app.notices = (Notices){0};  // A tap says it again: a notice that's there already wouldn't change.
    g_app.notice_count = 0;
    render("settings_update_brewstore");
    g_app.settings_cursor = SETTING_UPDATE_CHECK;
    press(HidNpadButton_Left);
    expect(!g_app.config.update_check, "the daily look can be turned off");
    press(HidNpadButton_Right);
    g_app.settings_cursor = SETTING_OPEN_DIAGNOSTICS;
    stubUpdateSet(UPDATE_IDLE, UPDATE_PLACE_LOOSE, "", NULL);
}

static void settingsScenes(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    expect(tap(HIT_MENU_BUTTON, 0) && g_app.overlay == OVERLAY_MENU, "a tap on the title opens the menu");
    render("menu");
    expect(tap(HIT_OVERLAY_OUT, 0) && g_app.overlay == OVERLAY_NONE, "a tap outside closes it");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_MENU, "+ opens it");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_EXIT && !g_app.quit, "+ again asks");
    render("exit");
    expect(tap(HIT_MENU_ITEM, EXIT_CANCEL) && g_app.overlay == OVERLAY_NONE && !g_app.quit, "Cancel stays");
    press(HidNpadButton_Plus);
    press(HidNpadButton_Plus);
    press(HidNpadButton_Plus);
    expect(g_app.quit, "+ a third time exits");
    g_app.quit = false;
    g_app.overlay = OVERLAY_NONE;
    press(HidNpadButton_Plus);
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_SETTINGS, "A on Settings opens it");
    render("settings");
    settingsPage(SETTING_OPEN_SOUND, SETTINGS_PAGE_SOUND, "settings_sound");
    press(HidNpadButton_B);
    expect(g_app.settings_page == SETTINGS_PAGE_MAIN && g_app.settings_cursor == SETTING_OPEN_SOUND, "B goes back");
    settingsPage(SETTING_OPEN_TUNING, SETTINGS_PAGE_TUNING, "settings_tuning");
    expect(tap(HIT_SETTINGS_BACK, 0) && g_app.settings_page == SETTINGS_PAGE_MAIN, "the Back button too");
    settingsPage(SETTING_OPEN_DISPLAY, SETTINGS_PAGE_DISPLAY, "settings_display");
    g_app.notices = (Notices){0};
    press(HidNpadButton_B);
    settingsPage(SETTING_ABOUT, SETTINGS_PAGE_ABOUT, "settings_about");
    g_app.settings_cursor = SETTING_CREDITS;
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_ABOUT, "A on the credits opens them");
    render("about");
    press(HidNpadButton_B);
    updateFlow();
    settingsPage(SETTING_OPEN_DIAGNOSTICS, SETTINGS_PAGE_DIAGNOSTICS, "settings_diagnostics");
    press(HidNpadButton_B);
    expect(g_app.settings_page == SETTINGS_PAGE_ABOUT && g_app.settings_cursor == SETTING_OPEN_DIAGNOSTICS,
           "B goes back to About");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_NONE, "+ closes Settings");
    appNotify(&g_app, NOTICE_ERROR, T("The microphone couldn't be opened."), g_now);
    g_now += NOTICE_SLIDE_NS;
    g_app.notice_count = noticeVisible(&g_app.notices, g_now, g_app.notice_views);
    render("notice");
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
}

static void saveFlow(void)
{
    appMetroSetBpm(&g_app, 87, g_now);
    expect(g_app.changed_ns != 0, "a change is to be saved");
    frames(120);
    expect(g_app.changed_ns == 0, "and it is, after a while");
    Config c;
    configLoad(&c, CONFIG);
    expect(c.bpm == 87 && c.mic_asked, "the file has it");
    g_app.view = VIEW_TUNER;
    frames(60);
    expect(g_stub_mic.open, "open before leaving");
    appExit(&g_app);
    expect(!g_stub_mic.open, "leaving closes the microphone");
}

// KAI_LANG_FILE: draw in that language.
static void useLanguageFile(void)
{
    static char text[1 << 18];
    const char *path = getenv("KAI_LANG_FILE");
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f)
        return;
    size_t n = fread(text, 1, sizeof(text), f);
    fclose(f);
    if (!langLoadText(text, n))
        problem("LANG", path, "isn't a language file");
}

int main(int argc, char **argv)
{
    g_dir = argc > 1 ? argv[1] : ".";
    if (!fontInit()) {
        fprintf(stderr, "fonts failed\n");
        return 1;
    }
    if (system("rm -rf " CONFIG " && mkdir -p " CONFIG) != 0)
        return 1;
    engineInit(&g_engine);
    tunerInit(&g_tuner);
    appInit(&g_app, CONFIG, &g_engine, &g_tuner);
    appStartUpdates(&g_app, "sdmc:/switch/kaijam/KaiJam.nro");
    languagesFind(NULL);
    useLanguageFile();
    const char *file = getenv("KAI_LANG_FILE");  // ".../lang_de.txt": "de", in the app.
    const char *id = file ? strstr(file, "lang_") : NULL;
    if (id)
        snprintf(g_app.config.language, sizeof(g_app.config.language), "%.2s", id + 5);
    snprintf(g_app.config.language_name, sizeof(g_app.config.language_name), "%s", langName());
    g_app.sys = (SysInfo){true, 21, 47, true, 82, true};
    frame(16);
    metronomeScenes();
    accentsFlow();
    tapTempoFlow();
    tonesScenes();
    toneFuzz();
    micPrivacyFlow();
    tunerReadings();
    tunerFailures();
    settingsScenes();
    saveFlow();
    fontExit();
    printf("%d targets and %d flow checks, %d problems\n", g_targets, g_flows, g_problems);
    return g_problems ? 1 : 0;
}
