// SPDX-License-Identifier: MIT
#include "synth.h"

#include <math.h>
#include <string.h>

#include "meter.h"

#define TABLE_SIZE 4096
#define ATTACK_STEP (1.0f / 480)       // 10 ms up,
#define RELEASE_STEP (1.0f / 1440)     // 30 ms down.
#define GLIDE 0.004                    // How much of a new pitch is taken each sample.
#define CLICK_ATTACK 24                // Half a millisecond.
#define CLICK_SILENT 0.0003f           // Under this (-70 dB) a click is over.
#define CROSS_PITCH 0.7                // A polyrhythm's click, under the beats'.
#define TRIANGLE_TOP_HZ 18000.0        // No harmonic over this: they'd fold back.
#define FORK_OVERTONE 6.27             // A fork's second mode, about 6.27 times the first.
#define FORK_OVERTONE_LEVEL 0.12f
#define FORK_SECONDS 2.5               // Time constants,
#define FORK_OVERTONE_SECONDS 0.25
#define FORK_FOLLOW 0.01f              // and how fast a new strike is reached, so it doesn't jump.

static float g_sine[TABLE_SIZE + 1];

// The full sound's cycles, with fewer harmonics the higher the note, so none
// goes over TOP_HARMONIC_HZ. Each reaches 1 and no more.
static const int SHAPE_HARMONICS[] = {64, 40, 24, 16, 12, 8, 6, 4, 3, 2, 1};
#define SHAPES_FULL ((int)(sizeof(SHAPE_HARMONICS) / sizeof(SHAPE_HARMONICS[0])))
#define TOP_HARMONIC_HZ 4000.0
#define FULL_SLOPE 0.25  // A harmonic's level: 1 / k to this.
static float g_full[SHAPES_FULL][TABLE_SIZE + 1];
static float g_full_peak[SHAPES_FULL];  // What each was divided by.

// The blend's loudness, worked out once for each semitone: its harmonics
// through a small speaker (as assumed here: it falls under SPEAKER_HZ, 12 dB
// an octave) and an ear (the A curve), brought to the same for all of them.
#define EVEN_LOW 12
#define EVEN_COUNT 109  // Semitones, up to C9.
#define SPEAKER_HZ 500.0
#define EVEN_AT_HZ 110.0     // As loud as this note,
#define EVEN_LEVEL 1.41      // at this many times its level (3 dB: it peaks far from the limit),
#define EVEN_MAX 1.6         // or as near as this allows.
static float g_even[EVEN_COUNT];

static int shapeFor(double hz)
{
    int shape = 0;
    while (shape < SHAPES_FULL - 1 && SHAPE_HARMONICS[shape] * hz > TOP_HARMONIC_HZ)
        shape++;
    return shape;
}

// The highest ones are softer, so it isn't harsh.
static double harmonicLevel(int k, int count)
{
    return (1.0 - 0.7 * (k - 1) / count) * pow(k, -FULL_SLOPE);
}

// Their phases (Schroeder's) spread the harmonics over the cycle: louder for the same peak.
static void makeShape(int shape)
{
    int count = SHAPE_HARMONICS[shape];
    float peak = 0.0f;
    for (int i = 0; i <= TABLE_SIZE; i++) {
        double sum = 0, turn = 2.0 * M_PI * (i % TABLE_SIZE) / TABLE_SIZE;
        for (int k = 1; k <= count; k++) {
            sum += harmonicLevel(k, count) * sin(turn * k + M_PI * k * (k - 1) / count);
        }
        g_full[shape][i] = (float)sum;
        peak = fmaxf(peak, fabsf(g_full[shape][i]));
    }
    g_full_peak[shape] = peak;
    for (int i = 0; i <= TABLE_SIZE; i++)
        g_full[shape][i] /= peak;
}

float synthBlend(double hz)
{
    double part = log2(SYNTH_BLEND_PURE_HZ / hz) / log2(SYNTH_BLEND_PURE_HZ / SYNTH_BLEND_FULL_HZ);
    return part <= 0 ? 0.0f : part >= 1 ? 1.0f : (float)part;
}

// How much of a frequency's power a small speaker and an ear let through.
static double heardShare(double hz)
{
    double f2 = hz * hz, ratio = SPEAKER_HZ / hz;
    double a = 1.2589 * 12194.0 * 12194.0 * f2 * f2 /
               ((f2 + 20.6 * 20.6) * sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
    return a * a / (1 + ratio * ratio * ratio * ratio);
}

// The power heard of the blend at hz.
static double heardPower(double hz)
{
    int shape = shapeFor(hz), count = SHAPE_HARMONICS[shape];
    double blend = synthBlend(hz), power = 0;
    for (int k = 1; k <= count; k++) {  // The first one is in phase with the pure tone.
        double level = blend * harmonicLevel(k, count) / g_full_peak[shape] + (k == 1 ? 1 - blend : 0);
        power += level * level * heardShare(hz * k);
    }
    return power;
}

static void makeEven(void)
{
    double target = heardPower(EVEN_AT_HZ) * EVEN_LEVEL * EVEN_LEVEL;
    for (int i = 0; i < EVEN_COUNT; i++) {
        double even = sqrt(target / heardPower(440.0 * pow(2.0, (i + EVEN_LOW - 69) / 12.0)));
        g_even[i] = (float)(even > EVEN_MAX ? EVEN_MAX : even);
    }
}

static float evenFor(double hz)
{
    double at = 69 + 12 * log2(hz / 440.0) - EVEN_LOW;
    int i = at <= 0 ? 0 : at >= EVEN_COUNT - 2 ? EVEN_COUNT - 2 : (int)at;
    float part = (float)(at - i);
    part = part < 0 ? 0 : part > 1 ? 1 : part;
    return g_even[i] + (g_even[i + 1] - g_even[i]) * part;
}

void synthInit(void)
{
    for (int i = 0; i <= TABLE_SIZE; i++)
        g_sine[i] = (float)sin(2.0 * M_PI * i / TABLE_SIZE);
    for (int s = 0; s < SHAPES_FULL; s++)
        makeShape(s);
    makeEven();
}

// A cycle kept in a table, at a phase in turns (0 to 1).
static float lookUp(const float *table, double phase)
{
    double at = phase * TABLE_SIZE;
    int i = (int)at;
    float part = (float)(at - i);
    return table[i & (TABLE_SIZE - 1)] * (1.0f - part) + table[(i & (TABLE_SIZE - 1)) + 1] * part;
}

static float sine(double phase)
{
    return lookUp(g_sine, phase);
}

static double advance(double phase, double step)
{
    phase += step;
    return phase >= 1.0 ? phase - floor(phase) : phase;
}

// What's left after a sample of something with this time constant.
static float decayOf(double seconds)
{
    return (float)exp(-1.0 / (seconds * SYNTH_RATE));
}

void voiceTone(Voice *v, int id, int wave, double hz)
{
    memset(v, 0, sizeof(*v));
    v->type = VOICE_TONE;
    v->id = id;
    v->wave = wave >= 0 && wave < WAVE_COUNT ? wave : WAVE_SINE;
    v->shape = shapeFor(hz);
    v->blend = v->blend_to = synthBlend(hz);
    v->even = v->even_to = evenFor(hz);
    v->target = 1.0f;
    v->share = 1.0f;
    v->step = v->step_to = hz / SYNTH_RATE;
    v->overtone = FORK_OVERTONE_LEVEL;
    v->strike_decay = decayOf(FORK_SECONDS);
    v->overtone_decay = decayOf(FORK_OVERTONE_SECONDS);
    v->strike = 1.0f;
}

void voiceRetune(Voice *v, double hz)
{
    v->step_to = hz / SYNTH_RATE;
    v->blend_to = synthBlend(hz);
    v->even_to = evenFor(hz);
}

bool voiceCanRetune(const Voice *v, double hz)
{
    if (v->wave == WAVE_FORK)
        return hz / SYNTH_RATE == v->step_to;  // Another note is struck: it'd be as faint as the one dying out.
    return (v->wave != WAVE_FULL && v->wave != WAVE_BLEND) || v->shape == shapeFor(hz);
}

void voiceRelease(Voice *v)
{
    if (v->type != VOICE_TONE)
        return;
    v->releasing = true;
    v->target = 0.0f;
}

// Frequency, time constant and level of a click's partials and noise.
typedef struct {
    float hz[2], seconds[3], level[3];
} ClickShape;

static const ClickShape SHAPES[CLICK_COUNT] = {
    [CLICK_WOOD] = {{1250, 2090}, {0.014f, 0.007f, 0.002f}, {0.75f, 0.35f, 0.20f}},
    [CLICK_BEEP] = {{1000, 2000}, {0.030f, 0.020f, 0.001f}, {0.80f, 0.10f, 0.00f}},
    [CLICK_TICK] = {{3200, 5100}, {0.004f, 0.003f, 0.006f}, {0.30f, 0.25f, 0.55f}},
    [CLICK_BELL] = {{587, 845}, {0.090f, 0.070f, 0.002f}, {0.50f, 0.45f, 0.10f}},
};

void voiceCross(Voice *v, int kind)
{
    voiceClick(v, kind, METER_MEDIUM, false);
    for (int i = 0; i < 2; i++) {
        v->partial_step[i] *= CROSS_PITCH;
        v->partial[i] = v->partial_step[i];
    }
}

void voiceClick(Voice *v, int kind, int accent, bool sub)
{
    static const float PITCH[METER_ACCENTS] = {1.0f, 1.0f, 1.19f, 1.5f};
    static const float LOUD[METER_ACCENTS] = {0.0f, 0.55f, 0.75f, 1.0f};
    const ClickShape *s = &SHAPES[kind >= 0 && kind < CLICK_COUNT ? kind : CLICK_WOOD];
    int a = accent >= 0 && accent < METER_ACCENTS ? accent : METER_NORMAL;
    float pitch = sub ? 0.84f : PITCH[a], loud = sub ? 0.35f : LOUD[a];
    memset(v, 0, sizeof(*v));
    v->type = VOICE_CLICK;
    v->noise = 0x12345678u;
    for (int i = 0; i < 2; i++) {
        v->partial_step[i] = (double)(s->hz[i] * pitch) / SYNTH_RATE;
        v->partial[i] = v->partial_step[i];  // Its first sample isn't 0: it sounds from its frame on.
    }
    for (int i = 0; i < 3; i++) {
        v->level[i] = s->level[i] * loud;
        v->decay[i] = decayOf(s->seconds[i]);
    }
}

static float triangle(const Voice *v)
{
    float sum = 0.0f, sign = 1.0f;
    for (int i = 0; i < SYNTH_HARMONICS; i++, sign = -sign) {
        int k = 2 * i + 1;
        if (i > 0 && v->step * k * SYNTH_RATE > TRIANGLE_TOP_HZ)
            break;
        double phase = v->phase * k;
        sum += sign * sine(phase - floor(phase)) / (float)(k * k);
    }
    return sum * 0.81f;  // 8 / pi^2: a triangle that reaches 1.
}

static float tuningFork(Voice *v)
{
    if (v->t >= SYNTH_FORK_AGAIN_S * SYNTH_RATE) {
        v->t = 0;
        v->overtone = FORK_OVERTONE_LEVEL;
    }
    // How loud it is at t, reached smoothly: a new strike takes a few milliseconds.
    float loud = v->t == 0 ? 1.0f : v->strike * v->strike_decay;
    v->strike = loud;
    v->loud += (loud - v->loud) * FORK_FOLLOW;
    v->overtone *= v->overtone_decay;
    v->overtone_phase = advance(v->overtone_phase, v->step * FORK_OVERTONE);
    return v->loud * (sine(v->phase) + v->overtone * sine(v->overtone_phase)) * 0.9f;
}

static float blended(Voice *v)
{
    v->blend += (v->blend_to - v->blend) * (float)GLIDE;
    v->even += (v->even_to - v->even) * (float)GLIDE;
    float s = sine(v->phase);
    if (v->blend > 0.0005f)
        s += (lookUp(g_full[v->shape], v->phase) - s) * v->blend;
    return s * v->even;
}

static float toneNext(Voice *v)
{
    if (v->gain < v->target)
        v->gain = fminf(v->target, v->gain + ATTACK_STEP);
    else if (v->gain > v->target)
        v->gain = fmaxf(v->target, v->gain - RELEASE_STEP);
    if (v->releasing && v->gain <= 0.0f) {
        v->type = VOICE_OFF;
        return 0.0f;
    }
    v->step += (v->step_to - v->step) * GLIDE;
    if (fabs(v->step_to - v->step) < 1e-9)
        v->step = v->step_to;
    float s = v->wave == WAVE_TRIANGLE ? triangle(v)
              : v->wave == WAVE_FORK   ? tuningFork(v)
              : v->wave == WAVE_BLEND  ? blended(v)
              : v->wave == WAVE_FULL   ? lookUp(g_full[v->shape], v->phase)
                                       : sine(v->phase);
    v->phase = advance(v->phase, v->step);
    v->t++;
    return s * v->gain;
}

static float clickNext(Voice *v)
{
    float s = 0.0f;
    for (int i = 0; i < 2; i++) {
        s += v->level[i] * sine(v->partial[i]);
        v->partial[i] = advance(v->partial[i], v->partial_step[i]);
    }
    v->noise ^= v->noise << 13;
    v->noise ^= v->noise >> 17;
    v->noise ^= v->noise << 5;
    s += v->level[2] * ((float)(v->noise & 0xFFFF) / 32768.0f - 1.0f);
    for (int i = 0; i < 3; i++)
        v->level[i] *= v->decay[i];
    v->t++;
    if (v->t < CLICK_ATTACK)
        s *= (float)v->t / CLICK_ATTACK;
    if (v->level[0] + v->level[1] + v->level[2] < CLICK_SILENT)
        v->type = VOICE_OFF;
    return s;
}

float voiceNext(Voice *v)
{
    switch (v->type) {
    case VOICE_TONE: v->last = toneNext(v); break;
    case VOICE_CLICK: v->last = clickNext(v); break;
    default: v->last = 0.0f; break;
    }
    return v->last;
}
