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
#define LIGHT_DELAY_MIN -100  // Milliseconds.
#define LIGHT_DELAY_MAX 300
#define LIGHT_DELAY_STEP 10
#define VOLUME_STEP 5

typedef enum {
    LATENCY_LOW,   // 3 buffers of 10 ms.
    LATENCY_SAFE,  // 3 of 21 ms.
    LATENCY_COUNT,
} Latency;

// The tab KaiJam opens on.
typedef enum {
    START_METRONOME,
    START_TONES,
    START_TUNER,
    START_COUNT,
} StartView;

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

    int a4;                     // Hertz.
    int calibration;            // Tenths of a cent added to every note.
    int note_names;             // NoteNames.
    int instrument;             // Instrument, for Tones and the Tuner.
    Tuning custom;              // One's own strings.

    int bpm;
    int meter;                  // meter.h's index.
    int subdivision;            // 1 to METRO_SUBDIVISION_MAX.
    uint8_t accents[METER_COUNT][METER_BEATS_MAX];  // Each meter's, as they were left.

    int tone_note;              // MIDI.
    int tone_wave;              // ToneWave.
    bool mic_asked;             // The Tuner's notice about the microphone was accepted.
} Config;

void configDefaults(Config *c);
// Reads folder/settings.txt over the defaults; a missing file leaves them.
void configLoad(Config *c, const char *folder);
bool configSave(const Config *c, const char *folder);
// Frames in a sound buffer for a Latency.
int configBufferFrames(int latency);
