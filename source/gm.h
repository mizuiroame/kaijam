// SPDX-License-Identifier: MIT
// KaiJam's own instruments, made with code, without recordings: the 128
// General MIDI programs grouped into a few sounds (piano, electric piano,
// organ, plucked, bass, strings, brass, reeds, pipes, synths, bells), and a
// drum kit for the drum channel and the Pads. Two-operator FM voices and
// noise; a sine table made at the start. Pure, and for the sound thread: no
// memory, files or locks once it's made.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define GM_RATE 48000
#define GM_VOICES 48
#define GM_SONG_CHANNELS 16
#define GM_CH_PIANO 16    // The Piano tab's channel,
#define GM_CH_PADS 17     // and the Pads' (drums).
#define GM_CHANNELS 18
#define GM_KIT_ELECTRONIC 25  // A drum channel's program for the electronic kit (GM2's TR-808 is 25).

typedef enum {
    GM_VOICE_OFF,
    GM_VOICE_TONE,
    GM_VOICE_DRUM,
} GmVoiceType;

typedef struct {
    uint8_t program;
    uint8_t volume, expression;  // Controllers 7 and 11.
    bool sustain;                // The pedal (64).
    bool drums;
    bool muted;                  // Its notes aren't heard (the MIDI tab's channels).
    int16_t bend;                // -8192 to 8191: two semitones each way.
} GmChannel;

typedef struct {
    GmVoiceType type;
    uint8_t channel, note;
    bool key_down;        // Else, let go (it may still sound, by the pedal or by itself).
    bool releasing;
    uint32_t age;
    float velocity;       // 0 to 1, as heard.
    float env, env_peak;  // The envelope, and its attack's top.
    float attack, decay, sustain, release;  // Per sample: steps toward their targets.
    float index, index_end, index_decay;    // The FM depth, moving from its start to its end.
    float feedback, last_mod;
    float second;         // A second carrier, a little out of tune (chorus), its level.
    uint32_t phase, phase2, mod_phase;
    uint32_t step, step2, mod_step;
    float ratio;          // Modulator to carrier.
    float vibrato;        // Its depth, as a fraction of the step.
    uint32_t vib_phase;
    uint32_t t;           // Samples since it started.
    // A drum: a tone that falls in pitch, and noise through a filter.
    float tone_level, tone_decay, noise_level, noise_decay, sweep, sweep_decay;
    float low, high, low_coef, high_coef, metal;
    uint32_t noise;
    float last;
} GmVoice;

typedef struct {
    GmVoice voices[GM_VOICES];
    GmChannel channels[GM_CHANNELS];
    uint32_t next_age;
    float left_over;  // What a voice cut short was worth, fading out.
} GmSynth;

// Once, before any synth (the sine table).
void gmInit(void);
// All channels to their defaults, every voice off.
void gmReset(GmSynth *s);
void gmNoteOn(GmSynth *s, int channel, int note, int velocity);
void gmNoteOff(GmSynth *s, int channel, int note);
// A MIDI channel message (status with its channel, and its data).
void gmMessage(GmSynth *s, uint8_t status, uint8_t a, uint8_t b);
// The sustain pedal of a channel (any of the 18: the Piano's is 16).
void gmPedal(GmSynth *s, int channel, bool down);
// Every note of the channels in mask (bit c: channel c) fades out quickly; the pedal is let go.
void gmRelease(GmSynth *s, uint32_t mask);
// The same, but each note fades as its sound does when let go.
void gmKeysUp(GmSynth *s, uint32_t mask);
// The next sample of all the voices (about -1 to 1).
float gmNext(GmSynth *s);
int gmVoicesOn(const GmSynth *s);

// What the Piano tab offers, and the Pads.
typedef enum {
    GM_SOUND_PIANO,
    GM_SOUND_EPIANO,
    GM_SOUND_ORGAN,
    GM_SOUND_STRINGS,
    GM_SOUND_VIBES,
    GM_SOUND_SYNTH,
    GM_SOUND_COUNT,
} GmSound;
int gmSoundProgram(int sound);
const char *gmSoundName(int sound);  // In English: T() it.
// The name of a program's group ("Piano", "Strings"...), in English: T() it.
const char *gmProgramGroup(int program);
