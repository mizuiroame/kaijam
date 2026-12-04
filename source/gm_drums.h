// SPDX-License-Identifier: MIT
// A drum's sound, sample by sample: a body (a sine falling in pitch, and a
// second mode), noise through a filter, and "metal": six square waves at
// inharmonic ratios, as the drum machines make cymbals, band-passed and
// high-passed. The squares are band-limited (PolyBLEP), so their upper
// harmonics don't fold back down as a harsh hiss. Pure, for the sound thread.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gm_sounds.h"

#define GM_METAL_PARTIALS 6

// A state-variable filter (Simper's, trapezoidal): stable at any setting.
typedef struct {
    float a1, a2, a3, k;
    float ic1, ic2;
} GmSvf;

typedef struct {
    float level;
    float body, body2, body_decay, sweep, sweep_decay;
    uint32_t phase, phase2, step, step2;
    float noise, noise_decay;
    GmSvf noise_filter;
    uint8_t noise_mode;
    float click, click_decay;
    float metal, metal_decay;
    GmSvf metal_band, metal_high;
    uint32_t metal_phase[GM_METAL_PARTIALS], metal_step[GM_METAL_PARTIALS];
    float metal_gain[GM_METAL_PARTIALS];
    float attack, attack_step;
    uint32_t t, burst_len, burst_end;
    float burst, burst_decay;
    uint32_t seed;
} GmDrumVoice;

void gmDrumStart(GmDrumVoice *v, const GmDrum *d, uint32_t seed);
float gmDrumNext(GmDrumVoice *v);
// Every part has faded to silence.
bool gmDrumDone(const GmDrumVoice *v);
// Stopped short, as a closed hi-hat stops the open one.
void gmDrumChoke(GmDrumVoice *v);
