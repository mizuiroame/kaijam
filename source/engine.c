// SPDX-License-Identifier: MIT
#include "engine.h"

#include <math.h>
#include <string.h>

#define TONE_LEVEL 0.45f
#define CLICK_LEVEL 0.85f
#define INST_LEVEL 0.8f
#define VOLUME_FOLLOW 0.002f   // A new volume is reached in some milliseconds.
#define LEFT_OVER_DECAY 0.995f
#define KNEE 0.9f              // Louder than this bends, and never passes 1.
#define FULL 32767.0f

void engineInit(Engine *e)
{
    memset(e, 0, sizeof(*e));
    synthInit();
    metroInit(&e->metronome);
    e->click_gain = e->click_now = 1.0f;
    e->tone_gain = e->tone_now = 1.0f;
    e->inst_gain = e->inst_now = 1.0f;
    gmInit();
    gmReset(&e->gm);
    playerInit(&e->player);
    for (int i = 0; i < ENGINE_SOURCES; i++)
        spscInit(&e->commands[i], e->command_items[i], sizeof(EngineCommand), ENGINE_QUEUE);
    spscInit(&e->pulses, e->pulse_items, sizeof(MetroPulse), ENGINE_PULSES);
    spscInit(&e->probes, e->probe_items, sizeof(EngineProbe), ENGINE_PROBES);
}

bool engineSend(Engine *e, EngineSource from, const EngineCommand *command)
{
    return spscPush(&e->commands[from], command);
}

bool engineNextPulse(Engine *e, MetroPulse *out)
{
    return spscPop(&e->pulses, out);
}

bool engineNextProbe(Engine *e, EngineProbe *out)
{
    return spscPop(&e->probes, out);
}

// --- The sound thread ---

static float voiceGain(const Engine *e, const Voice *v)
{
    return v->type == VOICE_TONE ? TONE_LEVEL * v->share * e->tone_now : CLICK_LEVEL * e->click_now;
}

// A voice for a new sound: one that's off, else the oldest one fading or
// clicking, else the oldest. What it was playing fades out, not cut.
static Voice *takeVoice(Engine *e)
{
    Voice *best = NULL;
    int best_rank = 0;
    for (int i = 0; i < ENGINE_VOICES; i++) {
        Voice *v = &e->voices[i];
        int rank = v->type == VOICE_OFF ? 2 : v->releasing || v->type == VOICE_CLICK ? 1 : 0;
        if (!best || rank > best_rank || (rank == best_rank && v->age < best->age)) {
            best = v;
            best_rank = rank;
        }
    }
    if (best->type != VOICE_OFF)
        e->left_over += best->last * voiceGain(e, best);
    return best;
}

static Voice *findTone(Engine *e, int id)
{
    for (int i = 0; i < ENGINE_VOICES; i++) {
        Voice *v = &e->voices[i];
        if (v->type == VOICE_TONE && !v->releasing && v->id == id)
            return v;
    }
    return NULL;
}

static void toneOn(Engine *e, const EngineCommand *c)
{
    if (!(c->value > 0.0f) || c->value >= ENGINE_RATE / 2.0f)
        return;
    float level = c->level > 0.0f && c->level <= 1.0f ? c->level : 1.0f;
    Voice *v = findTone(e, c->id);
    if (v && v->wave == c->kind && voiceCanRetune(v, c->value)) {
        voiceRetune(v, c->value);
        v->share = level;
        return;
    }
    if (v)
        voiceRelease(v);  // Another sound: one fades out as the other comes in.
    v = takeVoice(e);
    voiceTone(v, c->id, c->kind, c->value);
    v->share = level;
    v->age = ++e->next_age;
}

static void click(Engine *e, int kind, int accent, bool sub)
{
    if (accent == METER_SILENT)
        return;
    Voice *v = takeVoice(e);
    voiceClick(v, kind, accent, sub);
    v->age = ++e->next_age;
}

// A pulse's clicks: the beat's, a subdivision's, or a polyrhythm's (whose
// grid pulses in between are silent; on the bar's first both sound).
static void clicks(Engine *e, const MetroPulse *p)
{
    if (!p->cross) {
        click(e, e->click_kind, p->accent, p->sub != 0);
        return;
    }
    if (p->sub == 0)
        click(e, e->click_kind, p->accent, false);
    if (p->on_cross) {
        Voice *v = takeVoice(e);
        voiceCross(v, e->click_kind);
        v->age = ++e->next_age;
    }
}

// The waiting tone with this id, or NULL.
static EngineCommand *waiting(Engine *e, int id)
{
    for (int i = 0; e->count_only && i < e->count_tones_n; i++)
        if (e->count_tones[i].id == id)
            return &e->count_tones[i];
    return NULL;
}

// A tone after a bar of clicks; if the metronome plays already, now. The
// notes of a chord sent one after another all wait for the same bar.
static void countIn(Engine *e, const EngineCommand *c)
{
    if (e->metronome.running && !e->count_only) {
        toneOn(e, c);
        return;
    }
    EngineCommand *same = waiting(e, c->id);
    if (same) {
        *same = *c;
        return;
    }
    if (!e->count_only) {
        e->count_tones_n = 0;
        e->count_only = true;
        metroStartCountIn(&e->metronome, atomic_load_explicit(&e->frame, memory_order_relaxed), 1);
    }
    if (e->count_tones_n < ENGINE_COUNT_TONES)
        e->count_tones[e->count_tones_n++] = *c;
}

// The tones waiting come now, and the metronome stops unless asked to go on.
static void endCountIn(Engine *e, bool keep_metronome)
{
    if (!e->count_only)
        return;
    e->count_only = false;
    if (!keep_metronome)
        metroStop(&e->metronome);
    for (int i = 0; i < e->count_tones_n; i++)
        toneOn(e, &e->count_tones[i]);
    e->count_tones_n = 0;
}

static void toneOff(Engine *e, int id)
{
    EngineCommand *same = waiting(e, id);
    if (same) {  // Stopped before it began; the count-in ends with the last one.
        *same = e->count_tones[--e->count_tones_n];
        if (e->count_tones_n == 0) {
            e->count_only = false;
            metroStop(&e->metronome);
        }
        return;
    }
    Voice *v = findTone(e, id);
    if (v)
        voiceRelease(v);
}

static void toneOnOrWaiting(Engine *e, const EngineCommand *c)
{
    EngineCommand *same = waiting(e, c->id);
    if (same)
        *same = *c;  // Retuned while it counts in.
    else
        toneOn(e, c);
}

static void metroStartNow(Engine *e)
{
    endCountIn(e, true);
    metroStart(&e->metronome, atomic_load_explicit(&e->frame, memory_order_relaxed));
}

static float unit(float v)
{
    return v > 0.0f ? fminf(v, 1.0f) : 0.0f;  // Not a number: 0.
}

static void silence(Engine *e, uint64_t frame)
{
    e->count_only = false;
    metroStop(&e->metronome);
    for (int i = 0; i < ENGINE_VOICES; i++)
        voiceRelease(&e->voices[i]);
    playerPause(&e->player, frame, &e->gm);
    gmRelease(&e->gm, ~0u);
}

static bool channelOk(int channel)
{
    return channel >= 0 && channel < GM_CHANNELS;
}

// The instruments' and the song's commands.
static void obeyInstrument(Engine *e, const EngineCommand *c, uint64_t frame)
{
    switch (c->type) {
    case ENGINE_NOTE_ON:
        gmNoteOn(&e->gm, c->kind, c->id, c->accent);
        if (c->at) {  // A finger's note: when it was read, and the sample that plays it.
            EngineProbe probe = {c->at, frame};
            spscPush(&e->probes, &probe);
        }
        break;
    case ENGINE_NOTE_OFF: gmNoteOff(&e->gm, c->kind, c->id); break;
    case ENGINE_PROGRAM:
        if (channelOk(c->kind))
            e->gm.channels[c->kind].program = (uint8_t)(c->id & 0x7F);
        break;
    case ENGINE_PEDAL:
        if (channelOk(c->kind))
            gmMessage(&e->gm, (uint8_t)(0xB0 | (c->kind & 0x0F)), 64, c->id ? 127 : 0);
        break;
    case ENGINE_KEYS_UP: gmKeysUp(&e->gm, (uint32_t)c->id); break;
    case ENGINE_INST_VOLUME: e->inst_gain = unit(c->value); break;
    case ENGINE_SONG: playerSetSong(&e->player, c->song, &e->gm); break;
    case ENGINE_SONG_PLAY: playerPlay(&e->player, frame); break;
    case ENGINE_SONG_PAUSE: playerPause(&e->player, frame, &e->gm); break;
    case ENGINE_SONG_SEEK: playerSeek(&e->player, c->at, frame, &e->gm); break;
    case ENGINE_SONG_SPEED: playerSetSpeed(&e->player, c->value, frame); break;
    case ENGINE_SONG_MUTE: playerSetMuted(&e->player, (uint16_t)c->id, &e->gm); break;
    case ENGINE_SONG_LOOP: e->player.loop = c->id != 0; break;
    case ENGINE_PROBE: {
        EngineProbe probe = {c->at, frame};
        spscPush(&e->probes, &probe);  // Full: that one isn't answered.
        break;
    }
    default: break;
    }
}

static void obey(Engine *e, const EngineCommand *c, uint64_t frame)
{
    switch (c->type) {
    case ENGINE_TONE_ON: toneOnOrWaiting(e, c); break;
    case ENGINE_TONE_OFF: toneOff(e, c->id); break;
    case ENGINE_TONE_COUNT_IN: countIn(e, c); break;
    case ENGINE_CLICK: click(e, c->kind, c->accent, false); break;
    case ENGINE_METRO_START: metroStartNow(e); break;
    case ENGINE_METRO_STOP:
        if (!e->count_only)  // Tones' count-in isn't the metronome the app started.
            metroStop(&e->metronome);
        break;
    case ENGINE_METRO_BPM: metroSetBpm(&e->metronome, c->id); break;
    case ENGINE_METRO_BAR: metroSetBar(&e->metronome, &c->bar); break;
    case ENGINE_METRO_PRACTICE: metroSetPractice(&e->metronome, &c->practice); break;
    case ENGINE_METRO_CLICK: e->click_kind = c->kind; break;
    case ENGINE_CLICK_VOLUME: e->click_gain = unit(c->value); break;
    case ENGINE_TONE_VOLUME: e->tone_gain = unit(c->value); break;
    case ENGINE_SILENCE: silence(e, frame); break;
    default: obeyInstrument(e, c, frame); break;
    }
}

static float bend(float v)
{
    float size = fabsf(v);
    if (size <= KNEE)
        return v;
    return copysignf(KNEE + (1.0f - KNEE) * tanhf((size - KNEE) / (1.0f - KNEE)), v);
}

// From frame on: the song's events at their samples, and the instruments.
static void mix(Engine *e, int16_t *stereo, int frames, uint64_t frame)
{
    for (int f = 0; f < frames; f++) {
        e->click_now += (e->click_gain - e->click_now) * VOLUME_FOLLOW;
        e->tone_now += (e->tone_gain - e->tone_now) * VOLUME_FOLLOW;
        e->inst_now += (e->inst_gain - e->inst_now) * VOLUME_FOLLOW;
        playerRun(&e->player, frame + (uint64_t)f, &e->gm);
        float sum = e->left_over + gmNext(&e->gm) * INST_LEVEL * e->inst_now;
        e->left_over *= LEFT_OVER_DECAY;
        for (int i = 0; i < ENGINE_VOICES; i++) {
            Voice *v = &e->voices[i];
            if (v->type == VOICE_OFF)
                continue;
            float gain = voiceGain(e, v);
            sum += voiceNext(v) * gain;
        }
        int16_t s = (int16_t)lrintf(bend(sum) * FULL);
        stereo[f * 2] = stereo[f * 2 + 1] = s;
    }
    if (fabsf(e->left_over) < 1e-6f)
        e->left_over = 0.0f;
}

static void publish(Engine *e, uint64_t frame)
{
    int on = 0;
    for (int i = 0; i < ENGINE_VOICES; i++)
        on += e->voices[i].type != VOICE_OFF;
    atomic_store_explicit(&e->voices_on, on, memory_order_relaxed);
    atomic_store_explicit(&e->metro_running, e->metronome.running, memory_order_relaxed);
    atomic_store_explicit(&e->counting_in, e->count_only, memory_order_relaxed);
    atomic_store_explicit(&e->inst_voices_on, gmVoicesOn(&e->gm), memory_order_relaxed);
    atomic_store_explicit(&e->song, e->player.song, memory_order_release);
    atomic_store_explicit(&e->song_playing, e->player.playing, memory_order_relaxed);
    atomic_store_explicit(&e->song_us, playerPosition(&e->player, frame), memory_order_relaxed);
    atomic_store_explicit(&e->frame, frame, memory_order_release);
}

void engineRender(Engine *e, int16_t *stereo, int frames)
{
    EngineCommand c;
    uint64_t start = atomic_load_explicit(&e->frame, memory_order_relaxed), end = start + (uint64_t)frames;
    for (int from = 0; from < ENGINE_SOURCES; from++)
        for (int n = 0; n < ENGINE_QUEUE && spscPop(&e->commands[from], &c); n++)
            obey(e, &c, start);
    int done = 0;
    MetroPulse p;
    while (metroNext(&e->metronome, end, &p)) {
        int at = (int)(p.frame - start);
        mix(e, stereo + done * 2, at - done, start + (uint64_t)done);
        done = at;
        if (e->count_only && p.bar_number >= 0) {  // Tones' count-in is over: its tone, from this sample.
            endCountIn(e, false);
            break;
        }
        if (!p.muted)
            clicks(e, &p);
        spscPush(&e->pulses, &p);  // Full: the light misses it, the sound doesn't.
    }
    mix(e, stereo + done * 2, frames - done, start + (uint64_t)done);
    publish(e, end);
}
