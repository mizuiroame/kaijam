// SPDX-License-Identifier: MIT
#include "gm_drums.h"

#include <math.h>
#include <string.h>

#include "gm.h"
#include "gm_sine.h"

#define PHASE_TO_FLOAT (1.0f / 4294967296.0f)
#define TURN 4294967296.0
#define QUIET 1e-3f            // -60 dB: a part is over.
#define RING_TO_QUIET 6.9f     // Time constants in a ring to -60 dB.
#define CLICK_S 0.004f         // A beater's or stick's click.
#define BURST_S 0.012f         // Each of a clap's bursts.
#define CHOKE_S 0.03f
#define FILTER_TOP (0.45f * GM_RATE)
#define FILTER_BOTTOM 20.0f

// The squares' pitches against the lowest, and their levels.
static const float METAL_RATIOS[GM_METAL_SETS][GM_METAL_PARTIALS] = {
    [GM_METAL_808] = {1.0f, 1.4827f, 1.8003f, 2.5460f, 2.6303f, 3.8967f},  // The TR-808's six oscillators.
    [GM_METAL_CYMBAL] = {1.0f, 1.3893f, 1.7411f, 2.1173f, 2.5389f, 3.1027f},
    [GM_METAL_BELL] = {1.0f, 1.5043f, 2.4317f, 2.7621f, 3.5179f, 4.0713f},
    [GM_METAL_COWBELL] = {1.0f, 1.4815f, 0, 0, 0, 0},  // The 808's cowbell: 540 and 800 Hz.
};
static const float METAL_GAINS[GM_METAL_SETS][GM_METAL_PARTIALS] = {
    [GM_METAL_808] = {0.17f, 0.17f, 0.17f, 0.17f, 0.17f, 0.17f},
    [GM_METAL_CYMBAL] = {0.17f, 0.17f, 0.17f, 0.17f, 0.17f, 0.17f},
    [GM_METAL_BELL] = {0.3f, 0.25f, 0.15f, 0.12f, 0.1f, 0.08f},
    [GM_METAL_COWBELL] = {0.5f, 0.5f, 0, 0, 0, 0},
};

static void svfSet(GmSvf *f, float hz, float q)
{
    hz = hz < FILTER_BOTTOM ? FILTER_BOTTOM : hz > FILTER_TOP ? FILTER_TOP : hz;
    float g = tanf((float)M_PI * hz / GM_RATE);
    f->k = 1.0f / (q > 0.1f ? q : 0.1f);
    f->a1 = 1.0f / (1.0f + g * (g + f->k));
    f->a2 = g * f->a1;
    f->a3 = g * f->a2;
    f->ic1 = f->ic2 = 0.0f;
}

// One sample through the filter: its low, band (unity at the centre) or high pass.
static inline float svfRun(GmSvf *f, float x, int mode)
{
    float v3 = x - f->ic2;
    float v1 = f->a1 * f->ic1 + f->a2 * v3;
    float v2 = f->ic2 + f->a2 * f->ic1 + f->a3 * v3;
    f->ic1 = 2.0f * v1 - f->ic1;
    f->ic2 = 2.0f * v2 - f->ic2;
    return mode == GM_NOISE_LOW ? v2 : mode == GM_NOISE_BAND ? f->k * v1 : x - f->k * v1 - v2;
}

// What falls to -60 dB in this many seconds, per sample.
static float ringFactor(float seconds)
{
    return seconds > 0 ? expf(-RING_TO_QUIET / (seconds * GM_RATE)) : 0.0f;
}

static uint32_t stepOf(double hz)
{
    hz = hz < 1.0 ? 1.0 : hz > GM_RATE / 2.0 ? GM_RATE / 2.0 : hz;
    return (uint32_t)(hz / GM_RATE * TURN);
}

static void startMetal(GmDrumVoice *v, const GmDrum *d)
{
    int set = d->metal_set < GM_METAL_SETS ? d->metal_set : GM_METAL_808;
    for (int i = 0; i < GM_METAL_PARTIALS; i++) {
        v->metal_step[i] = stepOf(d->metal_hz * METAL_RATIOS[set][i]);
        v->metal_gain[i] = METAL_GAINS[set][i];
        v->metal_phase[i] = v->seed * (uint32_t)(i + 1) * 0x9E3779B9u;  // Not all in step.
    }
    svfSet(&v->metal_band, d->metal_band_hz, d->metal_q);
    svfSet(&v->metal_high, d->metal_high_hz, 0.7f);
}

void gmDrumStart(GmDrumVoice *v, const GmDrum *d, uint32_t seed)
{
    memset(v, 0, sizeof(*v));
    v->seed = seed | 1u;
    v->level = d->level;
    v->body = d->body;
    v->body2 = d->body2;
    v->body_decay = ringFactor(d->body_s);
    v->sweep = d->sweep;
    v->sweep_decay = d->sweep_s > 0 ? expf(-1.0f / (d->sweep_s * GM_RATE)) : 0.0f;
    v->step = stepOf(d->hz);
    v->step2 = stepOf(d->hz * d->body2_ratio);
    v->noise = d->noise;
    v->noise_decay = ringFactor(d->noise_s);
    v->noise_mode = d->noise_mode;
    svfSet(&v->noise_filter, d->noise_hz, d->noise_q);
    v->click = d->click;
    v->click_decay = ringFactor(CLICK_S);
    v->metal = d->metal;
    v->metal_decay = ringFactor(d->metal_s);
    if (d->metal > 0)
        startMetal(v, d);
    v->attack_step = d->attack_s > 0 ? 1.0f / (d->attack_s * GM_RATE) : 1.0f;
    v->attack = v->attack_step;
    if (d->bursts > 0) {  // A clap: bursts of the noise, then its tail.
        v->burst_len = (uint32_t)(d->burst_gap_s * GM_RATE);
        v->burst_end = v->burst_len * (uint32_t)d->bursts;
        v->burst_decay = ringFactor(BURST_S);
    }
}

static inline float white(GmDrumVoice *v)
{
    uint32_t x = v->seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    v->seed = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}

// PolyBLEP: the step of a square, smoothed over the sample it falls in.
static inline float blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline float square(uint32_t phase, uint32_t step)
{
    float t = (float)phase * PHASE_TO_FLOAT, dt = (float)step * PHASE_TO_FLOAT;
    float half = (float)(uint32_t)(phase + 0x80000000u) * PHASE_TO_FLOAT;
    return (t < 0.5f ? 1.0f : -1.0f) + blep(t, dt) - blep(half, dt);
}

static float nextBody(GmDrumVoice *v)
{
    float s = gmSine(v->phase) * v->body;
    if (v->body2 > 0)
        s += gmSine(v->phase2) * v->body2;
    float bend = 1.0f + v->sweep;
    v->phase += (uint32_t)((float)v->step * bend);
    v->phase2 += (uint32_t)((float)v->step2 * bend);
    v->sweep = v->sweep > QUIET * QUIET ? v->sweep * v->sweep_decay : 0.0f;
    v->body *= v->body_decay;
    v->body2 *= v->body_decay;
    return s;
}

static float nextNoise(GmDrumVoice *v)
{
    float n = white(v), env;
    if (v->t < v->burst_end) {
        if (v->t % v->burst_len == 0)
            v->burst = 1.0f;
        env = v->burst * v->noise;
        v->burst *= v->burst_decay;
    } else {
        env = v->noise;
        v->noise *= v->noise_decay;
    }
    float out = svfRun(&v->noise_filter, n, v->noise_mode) * env + n * v->click;
    v->click = v->click > QUIET ? v->click * v->click_decay : 0.0f;  // Never down to denormals: they're slow.
    return out;
}

static float nextMetal(GmDrumVoice *v)
{
    float m = 0.0f;
    for (int i = 0; i < GM_METAL_PARTIALS; i++) {
        if (v->metal_gain[i] > 0)
            m += v->metal_gain[i] * square(v->metal_phase[i], v->metal_step[i]);
        v->metal_phase[i] += v->metal_step[i];
    }
    m = svfRun(&v->metal_band, m, GM_NOISE_BAND);
    m = svfRun(&v->metal_high, m, GM_NOISE_HIGH);
    float out = m * v->metal;
    v->metal *= v->metal_decay;
    return out;
}

float gmDrumNext(GmDrumVoice *v)
{
    float out = 0.0f;
    if (v->body > QUIET || v->body2 > QUIET)
        out += nextBody(v);
    if (v->noise > QUIET || v->click > QUIET || v->t < v->burst_end)
        out += nextNoise(v);
    if (v->metal > QUIET)
        out += nextMetal(v);
    if (v->attack < 1.0f) {
        out *= v->attack;
        v->attack += v->attack_step;
    }
    v->t++;
    return out * v->level;
}

bool gmDrumDone(const GmDrumVoice *v)
{
    return v->body <= QUIET && v->body2 <= QUIET && v->noise <= QUIET && v->click <= QUIET && v->metal <= QUIET &&
           v->t >= v->burst_end;
}

void gmDrumChoke(GmDrumVoice *v)
{
    float fast = ringFactor(CHOKE_S);
    v->body_decay = v->body_decay < fast ? v->body_decay : fast;
    v->noise_decay = v->noise_decay < fast ? v->noise_decay : fast;
    v->metal_decay = v->metal_decay < fast ? v->metal_decay : fast;
    v->burst_end = v->t;
}
