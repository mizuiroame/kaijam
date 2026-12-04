// SPDX-License-Identifier: MIT
#include "gm.h"

#include <math.h>
#include <string.h>

#include "gm_sounds.h"

#define SINE_BITS 12
#define SINE_SIZE (1 << SINE_BITS)
#define TURN 4294967296.0          // A whole turn of a phase.
#define SILENT 1e-3f              // -60 dB: off.
#define FADE_TO_SILENT 6.9f        // Time constants to reach it.
#define FAST_RELEASE_S 0.03f
#define LEFT_OVER_DECAY 0.995f
#define VOICE_LEVEL 0.32f          // Each voice's share: several together stay under the engine's knee.
#define VIBRATO_HZ 5.5
#define VIBRATO_AFTER (GM_RATE / 4)  // Samples before the vibrato comes in.
#define BEND_SEMITONES 2.0

static float g_sine[SINE_SIZE + 1];

void gmInit(void)
{
    for (int i = 0; i <= SINE_SIZE; i++)
        g_sine[i] = (float)sin(2.0 * M_PI * i / SINE_SIZE);
    gmSoundsInit();
}

static inline float sine(uint32_t phase)
{
    uint32_t i = phase >> (32 - SINE_BITS);
    float frac = (float)(phase & ((1u << (32 - SINE_BITS)) - 1)) * (1.0f / (float)(1u << (32 - SINE_BITS)));
    return g_sine[i] + (g_sine[i + 1] - g_sine[i]) * frac;
}

// A step per sample that reaches a fraction of the way in seconds (a time constant).
static float coef(float seconds)
{
    return seconds > 0 ? 1.0f - expf(-1.0f / (seconds * GM_RATE)) : 1.0f;
}

static uint32_t stepOf(double hz)
{
    hz = hz < 1.0 ? 1.0 : hz > GM_RATE / 2.0 ? GM_RATE / 2.0 : hz;
    return (uint32_t)(hz / GM_RATE * TURN);
}

static double noteHz(int note, int bend)
{
    return 440.0 * pow(2.0, (note - 69 + bend / 8192.0 * BEND_SEMITONES) / 12.0);
}

static void channelDefaults(GmChannel *c, bool drums)
{
    *c = (GmChannel){.volume = 100, .expression = 127, .drums = drums};
}

void gmReset(GmSynth *s)
{
    memset(s, 0, sizeof(*s));
    for (int c = 0; c < GM_CHANNELS; c++)
        channelDefaults(&s->channels[c], c == 9 || c == GM_CH_PADS);
}

static float channelGain(const GmChannel *c)
{
    float v = c->volume / 127.0f, e = c->expression / 127.0f;
    return c->muted ? 0.0f : v * v * e;
}

// A voice for a new note: one that's off, else the oldest fading, else the oldest.
static GmVoice *takeVoice(GmSynth *s)
{
    GmVoice *best = NULL;
    int best_rank = -1;
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        int rank = v->type == GM_VOICE_OFF ? 2 : v->releasing || !v->key_down ? 1 : 0;
        if (rank > best_rank || (rank == best_rank && v->age < best->age)) {
            best = v;
            best_rank = rank;
        }
    }
    if (best->type != GM_VOICE_OFF)
        s->left_over += best->last * channelGain(&s->channels[best->channel]);
    memset(best, 0, sizeof(*best));
    best->age = ++s->next_age;
    return best;
}

static void releaseVoice(GmVoice *v, float seconds)
{
    v->releasing = true;
    v->key_down = false;
    v->release = coef(seconds / FADE_TO_SILENT);
}

static void startTone(GmVoice *v, const GmPatch *p, int note, float velocity, int bend)
{
    v->type = GM_VOICE_TONE;
    float scale = p->pitch_decay ? powf(2.0f, (60 - note) / 24.0f) : 1.0f;
    scale = scale < 0.3f ? 0.3f : scale > 2.5f ? 2.5f : scale;
    v->env_peak = 1.0f;
    v->attack = 1.0f / (p->attack * GM_RATE + 1.0f);
    v->decay = coef(p->decay * scale);
    v->sustain = p->sustain;
    v->release = coef(p->release / FADE_TO_SILENT);  // A patch's release is how long it takes.
    float bright = 0.5f + 0.5f * velocity;
    v->index = p->index * bright;
    v->index_end = p->index_end * bright;
    v->index_decay = coef(p->index_time);
    v->feedback = p->feedback;
    v->second = p->second;
    v->ratio = p->ratio;
    v->vibrato = p->vibrato;
    double hz = noteHz(note, bend);
    v->step = stepOf(hz);
    v->step2 = stepOf(hz * p->second_ratio);
    v->mod_step = stepOf(hz * p->ratio);
    v->velocity = velocity * p->level;
}

static void startDrum(GmVoice *v, const GmDrum *d, float velocity)
{
    v->type = GM_VOICE_DRUM;
    v->velocity = velocity;
    v->step = stepOf(d->hz);
    v->mod_step = stepOf(d->hz * 1.48);
    v->sweep = d->sweep;
    v->sweep_decay = 1.0f - coef(d->sweep_s);
    v->tone_level = d->tone;
    v->tone_decay = 1.0f - coef(d->tone_s);
    v->noise_level = d->noise;
    v->noise_decay = 1.0f - coef(d->noise_s);
    v->low_coef = d->lowpass_hz > 0 ? 1.0f - expf(-2.0f * (float)M_PI * d->lowpass_hz / GM_RATE) : 1.0f;
    v->high_coef = d->highpass_hz > 0 ? 1.0f - expf(-2.0f * (float)M_PI * d->highpass_hz / GM_RATE) : 0.0f;
    v->metal = d->metal;
    v->index = d->bursts;  // A clap's bursts of noise.
    v->noise = 0x9E3779B9u ^ (uint32_t)(v->age * 2654435761u);
    v->env = 1.0f;
}

// The open hi-hat stops when the closed one or the pedal is struck.
static void choke(GmSynth *s, int channel, int note)
{
    if (note != 42 && note != 44)
        return;
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        if (v->type == GM_VOICE_DRUM && v->channel == channel && v->note == 46)
            v->noise_decay = v->tone_decay = 1.0f - coef(0.02f);
    }
}

void gmNoteOn(GmSynth *s, int channel, int note, int velocity)
{
    if (channel < 0 || channel >= GM_CHANNELS || note < 0 || note > 127)
        return;
    if (velocity <= 0) {
        gmNoteOff(s, channel, note);
        return;
    }
    GmChannel *c = &s->channels[channel];
    if (c->muted)
        return;
    gmNoteOff(s, channel, note);  // The same key again: the last one is let go.
    float vel = velocity > 127 ? 1.0f : velocity / 127.0f;
    vel = powf(vel, 1.5f);
    if (c->drums) {
        const GmDrum *d = gmDrum(c->program == GM_KIT_ELECTRONIC || c->program == 24, note);
        choke(s, channel, note);
        GmVoice *v = takeVoice(s);
        startDrum(v, d, vel);
        v->channel = (uint8_t)channel;
        v->note = (uint8_t)note;
        return;
    }
    GmVoice *v = takeVoice(s);
    startTone(v, gmPatch(c->program), note, vel, c->bend);
    v->channel = (uint8_t)channel;
    v->note = (uint8_t)note;
    v->key_down = true;
}

void gmNoteOff(GmSynth *s, int channel, int note)
{
    if (channel < 0 || channel >= GM_CHANNELS)
        return;
    const GmChannel *c = &s->channels[channel];
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        if (v->type != GM_VOICE_TONE || v->channel != channel || v->note != note || !v->key_down)
            continue;
        v->key_down = false;
        if (!c->sustain)
            v->releasing = true;
    }
}

void gmRelease(GmSynth *s, uint32_t mask)
{
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        if (v->type != GM_VOICE_OFF && (mask >> v->channel & 1u))
            releaseVoice(v, FAST_RELEASE_S);
    }
    for (int c = 0; c < GM_CHANNELS; c++)
        if (mask >> c & 1u)
            s->channels[c].sustain = false;
}

void gmKeysUp(GmSynth *s, uint32_t mask)
{
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        if (v->type == GM_VOICE_TONE && (mask >> v->channel & 1u)) {
            v->key_down = false;
            v->releasing = true;
        }
    }
    for (int c = 0; c < GM_CHANNELS; c++)
        if (mask >> c & 1u)
            s->channels[c].sustain = false;
}

void gmPedal(GmSynth *s, int channel, bool down)
{
    if (channel < 0 || channel >= GM_CHANNELS)
        return;
    s->channels[channel].sustain = down;
    if (down)
        return;
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        if (v->type == GM_VOICE_TONE && v->channel == channel && !v->key_down)
            v->releasing = true;
    }
}

static void bend(GmSynth *s, int channel, int value)
{
    s->channels[channel].bend = (int16_t)value;
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        if (v->type != GM_VOICE_TONE || v->channel != channel)
            continue;
        double hz = noteHz(v->note, value);
        double second = v->step ? (double)v->step2 / v->step : 1.0;
        v->step = stepOf(hz);
        v->step2 = stepOf(hz * second);
        v->mod_step = stepOf(hz * v->ratio);
    }
}

static void controller(GmSynth *s, int channel, int number, int value)
{
    GmChannel *c = &s->channels[channel];
    switch (number) {
    case 7: c->volume = (uint8_t)value; break;
    case 11: c->expression = (uint8_t)value; break;
    case 64: gmPedal(s, channel, value >= 64); break;
    case 120:
    case 123: gmRelease(s, 1u << channel); break;
    case 121:
        c->expression = 127;
        c->bend = 0;
        gmPedal(s, channel, false);
        break;
    default: break;
    }
}

void gmMessage(GmSynth *s, uint8_t status, uint8_t a, uint8_t b)
{
    int channel = status & 0x0F;
    a &= 0x7F;
    b &= 0x7F;
    switch (status & 0xF0) {
    case 0x80: gmNoteOff(s, channel, a); break;
    case 0x90: gmNoteOn(s, channel, a, b); break;
    case 0xB0: controller(s, channel, a, b); break;
    case 0xC0: s->channels[channel].program = a; break;
    case 0xE0: bend(s, channel, (a | b << 7) - 8192); break;
    default: break;
    }
}

static float nextTone(GmVoice *v)
{
    if (v->releasing)
        v->env -= v->env * v->release;
    else if (v->attack > 0) {
        v->env += v->attack;
        if (v->env >= v->env_peak) {
            v->env = v->env_peak;
            v->attack = 0;
        }
    } else
        v->env += (v->sustain - v->env) * v->decay;
    v->index += (v->index_end - v->index) * v->index_decay;
    float mod = sine(v->mod_phase + (uint32_t)(int32_t)(v->feedback * v->last_mod * (float)(TURN / 8)));
    v->last_mod = mod;
    uint32_t offset = (uint32_t)(int64_t)(v->index * mod * (float)(TURN / (2 * M_PI)));
    float out = sine(v->phase + offset);
    if (v->second > 0)
        out += v->second * sine(v->phase2 + offset);
    uint32_t step = v->step;
    if (v->vibrato > 0 && v->t > VIBRATO_AFTER) {
        v->vib_phase += (uint32_t)(VIBRATO_HZ / GM_RATE * TURN);
        step = (uint32_t)((float)step * (1.0f + v->vibrato * sine(v->vib_phase)));
    }
    v->phase += step;
    v->phase2 += v->step2;
    v->mod_phase += v->mod_step;
    if (v->env < SILENT && (v->releasing || (v->attack == 0 && v->sustain < SILENT)))
        v->type = GM_VOICE_OFF;
    return out * v->env * v->velocity;
}

static float noise(GmVoice *v)
{
    uint32_t x = v->noise;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    v->noise = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}

static float nextDrum(GmVoice *v)
{
    v->sweep *= v->sweep_decay;
    float tone = v->metal > 0 ? sine(v->phase + (uint32_t)(int32_t)(v->metal * sine(v->mod_phase) * (float)(TURN / 8)))
                              : sine(v->phase);
    v->phase += (uint32_t)((float)v->step * (1.0f + v->sweep));
    v->mod_phase += v->mod_step;
    float n = noise(v);
    v->low += (n - v->low) * v->low_coef;     // Lowpass,
    v->high += (v->low - v->high) * v->high_coef;
    float shaped = v->low - v->high;          // then what the highpass leaves.
    if (v->index > 0 && v->t > 0 && v->t % (GM_RATE / 100) == 0 && v->t <= (uint32_t)v->index * (GM_RATE / 100))
        v->noise_level = v->env;              // A clap: the noise again, every 10 ms.
    if (v->t == 0)
        v->env = v->noise_level;
    float out = tone * v->tone_level + shaped * v->noise_level;
    v->tone_level *= v->tone_decay;
    v->noise_level *= v->noise_decay;
    if (v->releasing)
        v->velocity -= v->velocity * v->release;
    if ((v->tone_level < SILENT && v->noise_level < SILENT) || v->velocity < SILENT)
        v->type = GM_VOICE_OFF;
    return out * v->velocity;
}

float gmNext(GmSynth *s)
{
    float sum = s->left_over;
    s->left_over *= LEFT_OVER_DECAY;
    if (fabsf(s->left_over) < 1e-6f)
        s->left_over = 0.0f;
    for (int i = 0; i < GM_VOICES; i++) {
        GmVoice *v = &s->voices[i];
        if (v->type == GM_VOICE_OFF)
            continue;
        float out = v->type == GM_VOICE_TONE ? nextTone(v) : nextDrum(v);
        v->t++;
        v->last = out * VOICE_LEVEL;
        sum += v->last * channelGain(&s->channels[v->channel]);
    }
    return sum;
}

int gmVoicesOn(const GmSynth *s)
{
    int on = 0;
    for (int i = 0; i < GM_VOICES; i++)
        on += s->voices[i].type != GM_VOICE_OFF;
    return on;
}
