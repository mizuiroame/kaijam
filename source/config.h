// SPDX-License-Identifier: MIT
// Settings kept on the card, in settings.txt in KaiJam's folder: one
// "key=value" per line, as the other Kai apps keep theirs.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "meter.h"
#include "tuning.h"

#define CONFIG_BACKGROUND_MAX 128
#define CONFIG_LANGUAGE_MAX 64
#define CONFIG_TAG_MAX 32
#define LIGHT_DELAY_MIN -100  // Milliseconds.
#define LIGHT_DELAY_MAX 300
#define LIGHT_DELAY_STEP 10
#define VOLUME_STEP 5
#define PRACTICE_STEP_MAX 20   // The speed trainer's step, in beats per minute,
#define PRACTICE_EVERY_MAX 16  // and the bars between steps.
#define PRACTICE_BARS_MAX 16   // Silent bars: those played, and those silent.

typedef enum {
    LATENCY_LOW,   // 3 buffers of 10 ms.
    LATENCY_SAFE,  // 3 of 21 ms.
    LATENCY_LOWEST,  // 3 of 5 ms: for the Piano and the Pads, if the console keeps up.
    LATENCY_COUNT,
} Latency;

// The tab KaiJam opens on.
typedef enum {
    START_METRONOME,
    START_TONES,
    START_TUNER,
    START_PIANO,
    START_PADS,
    START_MIDI,
    START_COUNT,
} StartView;

// The sound of the Tones tab.
typedef enum {
    TONE_AUTO,  // Pure, or full when the note is low.
    TONE_PURE,
    TONE_SOFT,
    TONE_FULL,
    TONE_FORK,
    TONE_SOUND_COUNT,
} ToneSound;

typedef struct {
    int accent;                 // Theme accent, see theme.h.
    char background[CONFIG_BACKGROUND_MAX];  // An image in the Backgrounds folder; empty for none.
    int background_blur;        // BackgroundBlur.
    bool clock_24h;             // 21:47 rather than 9:47 PM.
    int start_view;             // StartView.
    char language[CONFIG_LANGUAGE_MAX];       // Its id: "en", "es", or a file in config/lang; "" is English.
    char language_name[CONFIG_LANGUAGE_MAX];  // Its name, as Settings shows it (not kept: set at start).

    int latency;                // Latency.
    int click_sound;            // ClickKind.
    int click_volume, tone_volume;  // Percent.
    int light_delay;            // Milliseconds the beat's light waits.
    int inst_volume;            // Percent: the MIDI files'.

    int a4;                     // Hertz.
    int calibration;            // Tenths of a cent added to every note.
    int note_names;             // NoteNames.
    int instrument;             // Instrument, for Tones and the Tuner.
    Tuning custom;              // One's own strings.

    int bpm;
    int beats, beat_unit;       // The bar: 6/8 is 6 and 8.
    int subdivision;            // 1 to METRO_SUBDIVISION_MAX.
    int cross;                  // A polyrhythm against the bar's beats (metroCrossFits), else 0; over subdivision.
    int dotted;                 // 1: a compound bar (6/8, 9/8...) counts dotted notes, 3 of its notes each (practice.h).
    // Each number of beats' accents (1 to METER_BEATS_MAX), as they were left.
    uint8_t accents[METER_BEATS_MAX + 1][METER_BEATS_MAX];

    // Practice (practice.h): the speed trainer.
    int trainer_on;             // 0 or 1.
    int trainer_to, trainer_step, trainer_every;  // Beats per minute, beats per minute, bars.
    int mute_on;                // Silent bars: 0 or 1.
    int mute_play, mute_bars;   // Bars played, then bars silent.
    int count_in;               // 0 or 1: a bar of clicks before the metronome or a tone starts.

    int tone_note;              // MIDI.
    int tone_sound;             // ToneSound.
    int tone_chord;             // DroneChord: the note alone, with its fifth, or a chord.
    bool mic_asked;             // The Tuner's notice about the microphone was accepted.

    int midi_speed;             // Percent of the file's tempo.
    int midi_loop;              // 0 or 1: the song starts again at its end.
    int piano_sound;            // GmSound.
    int piano_octave;           // The keyboard's first C (keys.h).
    int piano_sustain;          // 0 or 1: the pedal down.
    int pads_kit;               // 0 acoustic, 1 electronic.

    bool update_check;          // Asks GitHub once a day for a newer KaiJam.
    long long update_checked;   // When it last asked (seconds since 1970), 0 never.
    char update_tag[CONFIG_TAG_MAX];  // The newer version it found then ("v0.2.0"), or "".
} Config;

void configDefaults(Config *c);
// Reads folder/settings.txt over the defaults; a missing file leaves them.
void configLoad(Config *c, const char *folder);
bool configSave(const Config *c, const char *folder);
// Frames in a sound buffer for a Latency.
int configBufferFrames(int latency);
