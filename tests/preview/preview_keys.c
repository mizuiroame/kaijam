// The preview's Piano and Pads: every choice by button and by touch, keys
// and pads played by A (held, then let go) and by a tap, heard each time,
// and the notes let go when the tab is left.
#include <stdatomic.h>

#include "buttons.h"
#include "gm.h"
#include "preview.h"

static int heard(void)
{
    frames(2);
    return atomic_load(&g_engine.inst_voices_on);
}

static void silence(void)
{
    appKeysRelease(&g_app);
    for (int i = 0; i < 300 && atomic_load(&g_engine.inst_voices_on) > 0; i++)
        frame(16);
}

static void pianoKeys(void)
{
    expect(g_app.piano_focus == PIANO_KEYS, "the keys have the ring first");
    g_app.piano_cursor = 0;
    press(HidNpadButton_A);
    expect(g_app.keys_button_note == 48 && heard() == 1, "A plays the first key, C3, and it's heard");
    uint64_t held[2];
    appKeysSounding(&g_app, held);
    expect(held[0] == 1ull << 48, "and it's lit");
    render("piano_playing");
    appKeysHeld(&g_app, HidNpadButton_A);
    expect(g_app.keys_button_note == 48, "it sounds while A is held");
    appKeysHeld(&g_app, 0);
    expect(g_app.keys_button_note == -1, "and lets go with A");
    press(HidNpadButton_Right);
    press(HidNpadButton_StickRRight);
    expect(g_app.piano_cursor == 2, "right, and the right stick's right: two keys on");
    press(HidNpadButton_Left);
    press(HidNpadButton_Left);
    press(HidNpadButton_Left);
    expect(g_app.piano_cursor == 24, "left from the first: the last key");
    unsigned sent = g_app.keys_sent;
    expect(tap(HIT_KEY, 61) && g_app.keys_sent == sent + 1 && g_app.piano_cursor == 13, "a tap on C#4 plays it");
    expect(tap(HIT_KEY, 50) && g_app.piano_cursor == 2, "and one on D3 under the black keys' row");
    silence();
}

static void pianoChoices(void)
{
    arrows("the Piano's sound", HIT_PIANO_SOUND);
    arrows("the Piano's keys", HIT_PIANO_OCTAVE);
    sameBoth("the pedal, by Y", HIT_PIANO_SUSTAIN, 1, HidNpadButton_Y);
    sameBoth("the next sound, by X", HIT_PIANO_SOUND, 1, HidNpadButton_X);
    sameBoth("an octave up, by R", HIT_PIANO_OCTAVE, 1, HidNpadButton_R);
    sameBoth("an octave down, by L", HIT_PIANO_OCTAVE, -1, HidNpadButton_L);
    g_app.config.piano_octave = KEYS_OCTAVE_MAX;
    press(HidNpadButton_R);
    expect(g_app.config.piano_octave == KEYS_OCTAVE_MAX, "no octave past the last");
    g_app.config.piano_octave = 3;
    g_app.config.piano_sustain = 1;
    g_app.config.piano_sound = GM_SOUND_EPIANO;
    g_app.piano_focus = PIANO_SUSTAIN;
    render("piano_choices");
    g_app.config.piano_sustain = 0;
    g_app.config.piano_sound = GM_SOUND_PIANO;
    appKeysSync(&g_app);
    g_app.piano_focus = PIANO_KEYS;
    ringOnly("the Piano's ring", &g_app.piano_focus, sizeof(g_app.piano_focus), PIANO_CONTROLS);
}

static void pads(void)
{
    press(HidNpadButton_ZR);
    expect(g_app.view == VIEW_PADS && g_app.pads_focus == PADS_PADS, "ZR: the Pads, the ring on them");
    g_app.pads_cursor = 12;
    press(HidNpadButton_A);
    expect(g_app.keys_button_note == 36 && heard() >= 1, "A on the kick: heard");
    render("pads_playing");
    appKeysHeld(&g_app, 0);
    press(HidNpadButton_Right);
    expect(g_app.pads_cursor == 13, "right: the next pad");
    unsigned sent = g_app.keys_sent;
    expect(tap(HIT_KEY, 38) && g_app.keys_sent == sent + 1 && g_app.pads_cursor == 8, "a tap on the snare");
    sameBoth("the kit, by X", HIT_PADS_KIT, 1, HidNpadButton_X);
    arrows("the kit", HIT_PADS_KIT);
    g_app.config.pads_kit = 1;
    render("pads_electronic");
    g_app.config.pads_kit = 0;
    appKeysSync(&g_app);
    g_app.pads_focus = PADS_PADS;
    ringOnly("the Pads' ring", &g_app.pads_focus, sizeof(g_app.pads_focus), PADS_CONTROLS);
    press(HidNpadButton_A);
    press(HidNpadButton_ZR);
    expect(g_app.view == VIEW_MIDI && g_app.keys_button_note == -1, "leaving the tab lets every note go");
}

void previewKeys(void)
{
    appSetView(&g_app, VIEW_TUNER, g_now);
    g_app.overlay = OVERLAY_NONE;  // The microphone's question, answered before.
    silence();  // The song before.
    press(HidNpadButton_ZR);
    expect(g_app.view == VIEW_PIANO, "ZR from the Tuner: the Piano");
    render("piano");
    pianoKeys();
    pianoChoices();
    pads();
    silence();
    appSetView(&g_app, VIEW_METRONOME, g_now);
}
