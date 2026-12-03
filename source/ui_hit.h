// Touch targets. The UI adds a region for each control as it draws it; a
// tap is matched against the regions of the last frame, topmost first, so
// touch areas always match what is on screen. (From KaiRadio.)
#pragma once

#include <stdbool.h>

#define HIT_MAX_REGIONS 256

typedef enum {
    HIT_TAB,           // arg: View.
    HIT_MENU_BUTTON,   // The title: opens the + menu.
    HIT_NOTICE,        // The notice bubble at the top: a tap sends it away. arg: its id.
    // The metronome.
    HIT_BPM,           // The number: for drags.
    HIT_BPM_STEP,      // arg: beats per minute to add.
    HIT_BEAT,          // arg: a beat of the bar. A tap changes its accent.
    HIT_BAR_BEATS,     // arg: -1 or 1: the number over the line,
    HIT_BAR_UNIT,      // the one under it,
    HIT_BAR_PRESET,    // or the next of the usual bars.
    HIT_SUBDIVISION,   // arg: -1 or 1.
    HIT_PRACTICE,      // arg: -1 or 1: the speed trainer on or off.
    HIT_METRO_COUNT,   // arg: -1 or 1: dotted counting on or off.
    HIT_METRO_PLAY,
    HIT_TAP_TEMPO,
    // Tones.
    HIT_NOTE,          // arg: a pitch class of the wheel.
    HIT_NOTE_STEP,     // arg: -1 or 1, a semitone.
    HIT_OCTAVE,        // arg: -1 or 1.
    HIT_STRING,        // arg: one of the instrument's strings. Plays or stops it.
    HIT_CUSTOM_NOTE,   // arg: semitones for the chosen string of My tuning.
    HIT_TONE_PLAY,
    HIT_WAVE,          // arg: -1 or 1.
    HIT_CHORD,         // arg: -1 or 1.
    HIT_A4,            // arg: hertz to add.
    HIT_INSTRUMENT,    // arg: -1 or 1. In the Tuner too.
    // The tuner.
    HIT_TUNER_STRING,  // arg: one of the instrument's strings, or -1 for none chosen.
    HIT_TUNER_ACTION,  // Freezes, listens, or tries again.
    // MIDI files.
    HIT_KEY,           // arg: a note of the Piano or a pad's (played by the live thread, or here if it can't).
    HIT_PIANO_SOUND,   // arg: -1 or 1.
    HIT_PIANO_OCTAVE,  // arg: -1 or 1.
    HIT_PIANO_SUSTAIN, // arg: -1 or 1 (either turns it on or off).
    HIT_PADS_KIT,      // arg: -1 or 1 (either changes it).
    HIT_MIDI_FILE,     // arg: a file of the list: plays it (or pauses it, if it's the one playing).
    HIT_MIDI_PAGE,     // arg: -1 or 1, a page of the list.
    HIT_MIDI_PLAY,     // Plays or pauses.
    HIT_MIDI_RESTART,  // To the start.
    HIT_MIDI_SKIP,     // arg: seconds back or on.
    HIT_MIDI_SEEK,     // arg: where in the song, in thousandths.
    HIT_MIDI_SPEED,    // arg: -1 or 1.
    HIT_MIDI_LOOP,     // arg: -1 or 1 (either turns it on or off).
    HIT_MIDI_CHANNEL,  // arg: a channel: silences it, or lets it be heard again.
    // Panels.
    HIT_MENU_ITEM,     // arg: MenuItem, ExitItem or MicItem.
    HIT_SETTING,       // arg: SettingRow. A tap picks a choice, a tap on the picked one steps it; a page opens.
    HIT_SETTING_STEP,  // arg: SettingRow * 2, + 1 for the right half: steps it back or forward.
    HIT_SETTINGS_BACK, // The Back button on a Settings page.
    HIT_SETUP_ROW,     // arg: a row of Saved setups.
    HIT_SETUP_ACTION,  // arg: SetupsAction, on the row picked.
    HIT_OVERLAY_OUT,   // Outside a panel: closes it.
} HitKind;

typedef struct {
    int x, y, w, h;
    HitKind kind;
    int arg;
} HitRegion;

void uiHitReset(void);
void uiHitAdd(int x, int y, int w, int h, HitKind kind, int arg);
// The topmost region at (x, y), or NULL.
const HitRegion *uiHitFind(int x, int y);
// The regions of the last frame, bottom first: for checks.
int uiHitCount(void);
const HitRegion *uiHitAt(int index);
// True for a panel's targets: the only ones that answer while one is open.
bool uiHitIsOverlayTarget(HitKind kind);
