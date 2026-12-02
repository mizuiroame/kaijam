// SPDX-License-Identifier: MIT
// The sound engine: 32 voices and the metronome, mixed into buffers by one
// thread (engineRender). Others only send it commands, through queues of
// their own without locks: the app's thread (ENGINE_FROM_APP) and the live
// input's (ENGINE_FROM_LIVE). Rendering takes no memory, files or locks.
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "metronome.h"
#include "spsc.h"
#include "synth.h"

#define ENGINE_RATE METRO_RATE
#define ENGINE_VOICES 32
#define ENGINE_QUEUE 128  // Commands waiting, from each thread.
#define ENGINE_PULSES 256  // Pulses the app hasn't taken.
#define ENGINE_COUNT_TONES 4  // Tones that can wait for one count-in (a chord).

typedef enum {
    ENGINE_FROM_APP,
    ENGINE_FROM_LIVE,
    ENGINE_SOURCES,
} EngineSource;

typedef enum {
    ENGINE_TONE_ON,       // id, wave, value: hertz. The same id again: retuned, not struck.
    ENGINE_TONE_OFF,      // id.
    ENGINE_TONE_COUNT_IN, // As ENGINE_TONE_ON, after a bar of the metronome (at once if it plays).
    ENGINE_CLICK,         // kind, accent: one click now.
    ENGINE_METRO_START,
    ENGINE_METRO_STOP,
    ENGINE_METRO_BPM,     // id: the tempo.
    ENGINE_METRO_BAR,     // bar.
    ENGINE_METRO_PRACTICE,  // practice: from the next bar.
    ENGINE_METRO_CLICK,   // kind: the metronome's sound.
    ENGINE_CLICK_VOLUME,  // value: 0 to 1.
    ENGINE_TONE_VOLUME,   // value: 0 to 1.
    ENGINE_SILENCE,       // Everything fades out; the metronome stops.
} EngineCommandType;

typedef struct {
    EngineCommandType type;
    int id;
    int kind;    // ClickKind or ToneWave.
    int accent;  // METER_*.
    float value;
    float level;  // A tone's, of a chord: 0 is 1 (alone).
    MetroBar bar;
    MetroPractice practice;
} EngineCommand;

typedef struct {
    Voice voices[ENGINE_VOICES];
    Metronome metronome;
    int click_kind;
    float click_gain, tone_gain;    // What's asked for,
    float click_now, tone_now;      // and what's in use, moving to it without a jump.
    float left_over;                // What a voice cut short was worth, fading out.
    uint64_t next_age;
    bool count_only;                // The metronome plays only a count-in, for
    EngineCommand count_tones[ENGINE_COUNT_TONES];  // these tones to start when it ends.
    int count_tones_n;

    EngineCommand command_items[ENGINE_SOURCES][ENGINE_QUEUE];
    Spsc commands[ENGINE_SOURCES];
    MetroPulse pulse_items[ENGINE_PULSES];
    Spsc pulses;

    // For any thread to read.
    _Atomic uint64_t frame;         // Samples rendered so far.
    _Atomic bool metro_running;
    _Atomic bool counting_in;       // A tone waits for its count-in.
    _Atomic int voices_on;
} Engine;

void engineInit(Engine *e);
// From its thread. False if the queue is full (the command is lost).
bool engineSend(Engine *e, EngineSource from, const EngineCommand *command);
// The sound thread: the next frames samples, left and right.
void engineRender(Engine *e, int16_t *stereo, int frames);
// The app's thread: the next pulse played, in order. False if there's none.
bool engineNextPulse(Engine *e, MetroPulse *out);
