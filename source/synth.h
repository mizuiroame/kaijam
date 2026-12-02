// SPDX-License-Identifier: MIT
// One voice of sound, made with code (no samples): a reference tone held
// until it's let go, or a click that dies out by itself. No voice starts,
// ends or changes with a jump.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SYNTH_RATE 48000
// Full up to the first, pure from the second on, in hertz.
#define SYNTH_BLEND_FULL_HZ 200.0
#define SYNTH_BLEND_PURE_HZ 1600.0
#define SYNTH_HARMONICS 8          // Of the triangle.
#define SYNTH_FORK_AGAIN_S 6       // The tuning fork is struck again after this long.

typedef enum {
    WAVE_SINE,
    WAVE_TRIANGLE,
    WAVE_FORK,
    WAVE_FULL,   // Many harmonics: a low note is heard by them on a small speaker.
    WAVE_BLEND,  // Full for low notes, pure for high ones, little by little; as loud for any note.
    WAVE_COUNT,
} ToneWave;

typedef enum {
    CLICK_WOOD,
    CLICK_BEEP,
    CLICK_TICK,
    CLICK_BELL,
    CLICK_COUNT,
} ClickKind;

typedef enum {
    VOICE_OFF,
    VOICE_TONE,
    VOICE_CLICK,
} VoiceType;

typedef struct {
    VoiceType type;
    bool releasing;       // A tone let go: fading out.
    int id;               // A tone's, as it was asked for.
    uint64_t age;         // The order it started in.
    int wave;
    int shape;            // The full sound's: how many harmonics it has room for.
    float blend, blend_to;  // Of the blend: how much of it is full,
    float even, even_to;    // and what makes it as loud as the others; each moves to its _to.
    float gain;           // A tone's envelope; it moves to target by steps.
    float share;          // A tone's share of a chord (1 alone).
    float target;
    double phase, step;   // In turns; step moves to step_to.
    double step_to;
    uint32_t t;           // Samples since it started (or was struck).
    float strike, loud;   // The fork's: how loud it still is, and as it's heard.
    float overtone, overtone_decay, strike_decay;
    double overtone_phase;
    // A click: two partials and noise, each dying out.
    float level[3], decay[3];
    double partial[2], partial_step[2];
    uint32_t noise;
    float last;           // The last sample it gave.
} Voice;

// Once, before any voice.
void synthInit(void);
void voiceTone(Voice *v, int id, int wave, double hz);
// A polyrhythm's click: the same sound, lower, to be told from the beats.
void voiceCross(Voice *v, int kind);
void voiceRetune(Voice *v, double hz);
// How much of the blend is full at hz (1 to 0).
float synthBlend(double hz);
// False if at hz it needs another shape: then a new voice takes over, so there's no jump.
bool voiceCanRetune(const Voice *v, double hz);
void voiceRelease(Voice *v);
// accent: METER_NORMAL or louder. sub: a subdivision's, softer and higher.
void voiceClick(Voice *v, int kind, int accent, bool sub);
// Its next sample (about -1 to 1). It turns itself off once it's silent.
float voiceNext(Voice *v);
