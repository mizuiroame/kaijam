// The preview's practice: the Metronome tab's Practice control and the
// Settings page Practice, each by button and by touch, and the speed trainer
// heard climbing while it plays, and silent bars.
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "practice.h"
#include "preview.h"
#include "stubs.h"

// The beat the light has now: the one heard.
static BeatShown heard(void)
{
    g_stub_clock.frame = atomic_load(&g_engine.frame) - 480 * 3;
    g_stub_clock.tick_ns = g_now;
    BeatShown shown = {0};
    appMetroBeat(&g_app, g_now, &shown);
    return shown;
}

static int heardBpm(void)
{
    return heard().bpm;
}

static void trainerFlow(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    g_app.metro_focus = METRO_TEMPO;
    arrows("the Practice control", HIT_PRACTICE);
    expect(g_app.metro_focus == METRO_PRACTICE, "a tap puts the ring on Practice");
    press(HidNpadButton_Right);
    expect(practiceMode(&g_app.config) == PRACTICE_TRAINER, "right turns the speed trainer on");
    g_app.config.bpm = 120;
    g_app.config.beats = 4;
    g_app.config.beat_unit = 4;
    g_app.config.subdivision = 1;
    g_app.config.trainer_to = 130;
    g_app.config.trainer_step = 5;
    g_app.config.trainer_every = 1;
    appMetroSync(&g_app);
    render("metronome_trainer_set");
    press(HidNpadButton_A);
    expect(g_app.metro_on, "A starts it");
    frames(100);  // 1 s of sound: the first bar, at 120.
    expect(heardBpm() == 120, "the first bar is at the tempo set");
    frames(200);  // 3 s: the second bar is at 125.
    expect(heardBpm() == 125, "the second bar is a step up");
    frames(400);  // 7 s: at 130, and it stays there.
    expect(heardBpm() == 130 && g_app.config.bpm == 120, "it stops at Up to, and the tempo set stays");
    render("metronome_trainer_playing");
    press(HidNpadButton_A);
    expect(!g_app.metro_on, "A stops it");
    press(HidNpadButton_Left);
    expect(practiceMode(&g_app.config) == PRACTICE_OFF, "left turns it off");
    g_app.metro_focus = METRO_TEMPO;
}

static void silentFlow(void)
{
    g_app.metro_focus = METRO_PRACTICE;
    press(HidNpadButton_Right);
    press(HidNpadButton_Right);
    expect(practiceMode(&g_app.config) == PRACTICE_MUTED, "right twice: silent bars");
    g_app.config.mute_play = 1;
    g_app.config.mute_bars = 1;
    appMetroSync(&g_app);
    render("metronome_silent_set");
    press(HidNpadButton_A);
    frames(100);  // 1 s: the first bar (2 s at 120) has clicks.
    expect(!heard().muted, "the first bar sounds");
    frames(200);  // 3 s: the second is silent.
    expect(heard().muted && g_app.metro_on, "the second is silent, and it goes on");
    render("metronome_silent_playing");
    frames(200);  // 5 s: the third sounds again.
    expect(!heard().muted, "the third sounds again");
    press(HidNpadButton_A);
    press(HidNpadButton_Right);
    expect(practiceMode(&g_app.config) == PRACTICE_BOTH, "then both");
    render("metronome_practice_both");
    press(HidNpadButton_Right);
    expect(practiceMode(&g_app.config) == PRACTICE_OFF, "and off again");
    g_app.metro_focus = METRO_TEMPO;
}

static void settingsFlow(void)
{
    press(HidNpadButton_Plus);
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_SETTINGS, "Settings opens");
    settingsPage(SETTING_OPEN_PRACTICE, SETTINGS_PAGE_PRACTICE, "settings_practice");
    g_app.settings_cursor = SETTING_TRAINER;
    press(HidNpadButton_A);
    expect(g_app.config.trainer_on, "A on Speed trainer turns it on");
    render("settings_practice_on");
    press(HidNpadButton_A);
    expect(!g_app.config.trainer_on, "and off");
    press(HidNpadButton_B);
    expect(g_app.settings_page == SETTINGS_PAGE_MAIN && g_app.settings_cursor == SETTING_OPEN_PRACTICE, "B goes back");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_NONE, "+ closes Settings");
}

// The count-in: a bar of clicks before the metronome's bar 1, and before a tone of Tones.
static void countInFlow(void)
{
    press(HidNpadButton_Plus);
    press(HidNpadButton_A);
    settingsPage(SETTING_OPEN_PRACTICE, SETTINGS_PAGE_PRACTICE, "settings_practice");
    g_app.settings_cursor = SETTING_COUNT_IN;
    press(HidNpadButton_A);
    expect(g_app.config.count_in == 1, "A on Count-in turns it on");
    render("settings_count_in");
    press(HidNpadButton_Plus);
    g_app.config.bpm = 120;
    appMetroSync(&g_app);
    press(HidNpadButton_A);
    frames(100);  // 1 s: inside the count-in bar (2 s at 120).
    BeatShown shown = heard();
    expect(shown.bar_number < 0 && !shown.muted, "Start plays a count-in bar first");
    render("metronome_count_in");
    frames(200);  // 3 s: bar 1.
    expect(heard().bar_number == 0, "then bar 1");
    press(HidNpadButton_A);
    appSetView(&g_app, VIEW_TONES, g_now);
    g_app.tones_focus = TONES_NOTE;
    press(HidNpadButton_A);
    frames(10);
    expect(g_app.tone_on && atomic_load(&g_engine.counting_in), "a tone waits for its count-in");
    render("tones_count_in");
    frames(250);
    expect(!atomic_load(&g_engine.counting_in) && atomic_load(&g_engine.voices_on) >= 1 &&
               !atomic_load(&g_engine.metro_running), "then it sounds, and the clicks stop");
    press(HidNpadButton_A);
    expect(!g_app.tone_on, "A stops it");
    g_app.config.count_in = 0;
    appMetroSync(&g_app);
    appSetView(&g_app, VIEW_METRONOME, g_now);
}

// Polyrhythms in the Subdivision control: 3:2 in 2/4, heard as beats and
// cross clicks; by button and by touch, and plain again where it doesn't fit.
static void polyFlow(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    g_app.config.beats = 2;
    g_app.config.beat_unit = 4;
    g_app.config.subdivision = 4;
    g_app.config.bpm = 60;
    appMetroSync(&g_app);
    g_app.metro_focus = METRO_SUBDIVISION;
    press(HidNpadButton_Right);
    expect(practiceCross(&g_app.config) == 3, "after In 4: Polyrhythm 3:2");
    press(HidNpadButton_A);
    frames(40);  // 0.4 s: past the grid's second pulse (1/3 s), before the second cross click (2/3 s).
    BeatShown shown = heard();
    expect(shown.beat == 0 && shown.sub == 1, "the grid of 2 by 3 under it");
    render("metronome_poly_3_2");
    press(HidNpadButton_A);
    g_app.metro_focus = METRO_TEMPO;
    expect(tap(HIT_SUBDIVISION, 1) && practiceCross(&g_app.config) == 5, "its right arrow: 5:2");
    expect(tap(HIT_SUBDIVISION, -1) && tap(HIT_SUBDIVISION, -1) && g_app.config.cross == 0 &&
               g_app.config.subdivision == 4, "left, left: In 4");
    g_app.config.beats = 3;
    press(HidNpadButton_Right);
    expect(practiceCross(&g_app.config) == 2, "in 3/4, 2:3 first");
    press(HidNpadButton_Right);
    expect(practiceCross(&g_app.config) == 4, "then 4:3");
    render("metronome_poly_4_3");
    g_app.config.beats = 4;
    expect(practiceCross(&g_app.config) == 0, "4/4: 4:3 doesn't fit, so it plays plain");
    g_app.config.cross = 0;
    g_app.config.subdivision = 1;
    g_app.config.bpm = 120;
    appMetroSync(&g_app);
    g_app.metro_focus = METRO_TEMPO;
}

// 6/8 counted in eighths or in dotted quarters: the control by button and by
// touch, the ring through it, taps on the pulses, and the light on the eighths.
static void dottedFlow(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    Config saved = g_app.config;
    g_app.config.beats = 6, g_app.config.beat_unit = 8, g_app.config.bpm = 120;
    g_app.config.subdivision = 1, g_app.config.cross = 0, g_app.config.dotted = 0;
    appMetroSync(&g_app);
    g_app.metro_focus = METRO_PRACTICE;
    press(HidNpadButton_Down);
    expect(g_app.metro_focus == METRO_COUNT, "6/8: Tempo counts is under Practice");
    render("metronome_6_8");
    arrows("tempo counts", HIT_METRO_COUNT);
    press(HidNpadButton_Right);
    expect(g_app.config.dotted && g_app.config.bpm == 40, "dotted: 120 eighths a minute are 40 dotted quarters");
    g_app.metro_focus = METRO_TEMPO;
    ringOnly("the ring through Tempo counts", &g_app.metro_focus, sizeof(g_app.metro_focus), METRO_CONTROLS);
    arrows("subdivision, dotted", HIT_SUBDIVISION);
    for (int by_button = 0; by_button < 2; by_button++) {
        tapReset(&g_app.tap);
        for (int i = 0; i < 4; i++, g_now += 1000 * MS) {
            if (by_button)
                press(HidNpadButton_Y);
            else
                expect(tap(HIT_TAP_TEMPO, 0), "the Tap button, dotted");
        }
        expect(g_app.config.bpm == 60 && g_app.config.dotted, "taps a second apart are 60 dotted quarters");
        g_app.config.bpm = 40;
    }
    g_app.config.subdivision = 3;
    g_app.config.trainer_on = 1, g_app.config.trainer_to = 90;
    appMetroSync(&g_app);
    appMetroToggle(&g_app);
    frames(120);
    expect(g_engine.metronome.bar.beats == 2 && g_engine.metronome.bar.subdivision == 3 && heard().bpm == 40,
           "dotted 6/8 plays 2 pulses of 3");
    render("metronome_6_8_dotted");
    appMetroToggle(&g_app);
    tap(HIT_METRO_COUNT, 1);
    expect(!g_app.config.dotted && g_app.config.bpm == 120 && g_app.config.trainer_to == 270, "a tap goes back to eighths");
    g_app.config = saved;
    appMetroSync(&g_app);
    g_app.metro_focus = METRO_TEMPO;
}

void previewPractice(void)
{
    dottedFlow();
    trainerFlow();
    silentFlow();
    settingsFlow();
    countInFlow();
    polyFlow();
}
