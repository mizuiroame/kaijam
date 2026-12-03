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

typedef struct {
    float hz, sweep, sweep_s;     // A tone, starting (1 + sweep) times higher.
    float tone, tone_s;           // Its level and how long it rings.
    float noise, noise_s;         // Noise,
    float lowpass_hz, highpass_hz; // through these filters (0: none).
    float metal;                  // FM for a metallic tone; 0 for a plain one.
    float bursts;                 // A clap's bursts of noise.
} GmDrum;

// Once, before any sound (gmInit does it).
void gmSoundsInit(void);
const GmPatch *gmPatch(int program);
const GmDrum *gmDrum(bool electronic, int note);
