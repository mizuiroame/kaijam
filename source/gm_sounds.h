// SPDX-License-Identifier: MIT
// The numbers of gm.c's sounds: a patch for each group of programs, and a
// drum for each note of the two kits.
#pragma once

#include <stdbool.h>

typedef struct {
    float ratio;                  // Modulator to carrier.
    float index, index_end;       // FM depth at the start and where it goes,
    float index_time;             // in seconds.
    float feedback;               // The modulator's own: brighter, toward a sawtooth.
    float attack, decay, sustain, release;  // Seconds (decay: a time constant), and a level.
    float second, second_ratio;   // A second carrier's level and pitch (chorus, or an octave).
    float vibrato;                // Depth, as a fraction of the pitch.
    float level;
    bool pitch_decay;             // Low notes ring longer (piano, plucked).
} GmPatch;

typedef enum { GM_NOISE_LOW, GM_NOISE_BAND, GM_NOISE_HIGH } GmNoiseMode;

// The ratios of a drum's six square waves (gm_drums.c).
typedef enum { GM_METAL_808, GM_METAL_CYMBAL, GM_METAL_BELL, GM_METAL_COWBELL, GM_METAL_SETS } GmMetalSet;

// A drum. Times in seconds; a "ring" is how long a part takes to fall 60 dB.
typedef struct {
    float hz, sweep, sweep_s;       // The body: a sine starting (1 + sweep) times higher, falling in sweep_s,
    float body, body_s;             // its level and ring,
    float body2, body2_ratio;       // and a second mode (a shell's), at this ratio, with the same ring.
    float noise, noise_s;           // Noise, and its ring,
    float noise_hz, noise_q;        // through a filter:
    GmNoiseMode noise_mode;
    float metal, metal_s;           // Six square waves, and their ring,
    float metal_hz;                 // the lowest's pitch,
    GmMetalSet metal_set;           // their ratios,
    float metal_band_hz, metal_q;   // through a band-pass,
    float metal_high_hz;            // then a high-pass.
    float click;                    // A stick's or beater's click.
    float attack_s;                 // A short rise (brushed, shaken), or 0.
    int bursts;                     // A clap: bursts of the noise,
    float burst_gap_s;              // this far apart, before its tail.
    float level;
} GmDrum;

// Once, before any sound (gmInit does it).
void gmSoundsInit(void);
const GmPatch *gmPatch(int program);
const GmDrum *gmDrum(bool electronic, int note);
