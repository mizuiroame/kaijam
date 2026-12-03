// The threads together, for the thread sanitizer: the sound thread renders
// while the app and the live input send commands and the app takes pulses and
// reads the clock; the capture thread writes the microphone's ring while the
// tuner listens and the app changes the string and takes readings.
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "engine.h"
#include "midi_build.h"
#include "micring.h"
#include "playclock.h"
#include "tuner.h"

#define BUFFERS 20000
#define BLOCKS 1500

static Engine g_engine;
static SharedClock g_clock;
static MicRing g_ring;
static Tuner g_tuner;
static _Atomic bool g_done, g_captured;
static long g_errors, g_pulses, g_readings, g_steady;
static MidiSong g_songs[2];
static MidiBuild g_file;

// Two songs of notes on every channel, to swap while the sound thread plays them.
static void makeSongs(void)
{
    for (int s = 0; s < 2; s++) {
        mbHeader(&g_file, 0, 1, 96);
        mbTrack(&g_file);
        for (int i = 0; i < 400; i++) {
            uint8_t channel = (uint8_t)(i % 16);
            mbEvent(&g_file, 0, (uint8_t)(0xC0 | channel), (uint8_t)(i % 128), 0);
            mbEvent(&g_file, 0, (uint8_t)(0x90 | channel), (uint8_t)(36 + i % 48), 100);
            mbEvent(&g_file, 12 + s, (uint8_t)(0x80 | channel), (uint8_t)(36 + i % 48), 0);
        }
        mbEndTrack(&g_file);
        g_errors += midiParse(g_file.bytes, g_file.size, &g_songs[s]) != MIDI_OK;
    }
}

// The MIDI tab's side: a song given, played, moved, sped up, silenced in part.
static void songSide(int i)
{
    static const EngineCommandType TYPES[] = {ENGINE_SONG_PLAY, ENGINE_SONG_SEEK, ENGINE_SONG_SPEED,
                                              ENGINE_SONG_MUTE, ENGINE_SONG_PAUSE, ENGINE_SONG_LOOP};
    EngineCommand c = {.type = TYPES[i % 6], .at = (uint64_t)(i % 50) * 100000, .value = 0.5f + (float)(i % 3) / 2,
                       .id = i % 7};
    if (i % 300 == 0)
        c = (EngineCommand){.type = ENGINE_SONG, .song = &g_songs[i / 300 % 2]};
    engineSend(&g_engine, ENGINE_FROM_APP, &c);
    const MidiSong *song = atomic_load(&g_engine.song);
    g_errors += song && song != &g_songs[0] && song != &g_songs[1];
    g_errors += song && atomic_load(&g_engine.song_us) > song->length_us;
    g_errors += atomic_load(&g_engine.inst_voices_on) > GM_VOICES;
}

static void *soundThread(void *arg)
{
    (void)arg;
    static int16_t out[1024 * 2];
    uint64_t played = 0;
    for (int i = 0; i < BUFFERS; i++) {
        int n = i % 3 ? 480 : 1024;
        engineRender(&g_engine, out, n);
        played += (uint64_t)n;
        PlayClock c = {played, played * 7, (uint32_t)n};
        sharedClockSet(&g_clock, &c);
    }
    atomic_store(&g_done, true);
    return NULL;
}

static void *liveThread(void *arg)
{
    (void)arg;
    while (!atomic_load(&g_done)) {
        EngineCommand c = {.type = ENGINE_CLICK, .kind = CLICK_WOOD, .accent = METER_NORMAL};
        engineSend(&g_engine, ENGINE_FROM_LIVE, &c);
        // A finger on the Piano: on, stamped for the diagnostics, and off.
        EngineCommand on = {.type = ENGINE_NOTE_ON, .kind = GM_CH_PIANO, .id = 60, .accent = 100, .at = 1};
        EngineCommand off = {.type = ENGINE_NOTE_OFF, .kind = GM_CH_PIANO, .id = 60};
        engineSend(&g_engine, ENGINE_FROM_LIVE, &on);
        engineSend(&g_engine, ENGINE_FROM_LIVE, &off);
        usleep(50);
    }
    return NULL;
}

static void appSide(void)
{
    uint64_t last = 0;
    EngineCommand start = {.type = ENGINE_METRO_START};
    engineSend(&g_engine, ENGINE_FROM_APP, &start);
    for (int i = 0; !atomic_load(&g_done); i++) {
        EngineCommand bpm = {.type = ENGINE_METRO_BPM, .id = 20 + i % 281};
        EngineCommand bar = {.type = ENGINE_METRO_BAR,
                             .bar = {.beats = 1 + i % 12, .subdivision = 1 + i % 4, .accents = {3, 1, 2, 0}}};
        EngineCommand tone = {.type = i % 2 ? ENGINE_TONE_ON : ENGINE_TONE_OFF, .id = i % 40, .kind = i % WAVE_COUNT,
                              .value = 100.0f + (float)(i % 900)};
        engineSend(&g_engine, ENGINE_FROM_APP, &bpm);
        engineSend(&g_engine, ENGINE_FROM_APP, &bar);
        engineSend(&g_engine, ENGINE_FROM_APP, &tone);
        songSide(i);
        MetroPulse p;
        while (engineNextPulse(&g_engine, &p)) {
            g_errors += p.frame < last;
            last = p.frame;
            g_pulses++;
        }
        EngineProbe probe;
        while (engineNextProbe(&g_engine, &probe))
            g_errors += probe.sent != 1;
        PlayClock c = sharedClockGet(&g_clock);
        g_errors += c.tick_ns != c.frame * 7;  // Never half of one and half of another.
        g_errors += atomic_load(&g_engine.voices_on) > ENGINE_VOICES;
        usleep(20);
    }
}

static void *captureThread(void *arg)
{
    (void)arg;
    static int16_t block[480 * 2];
    for (int n = 0; n < BLOCKS; n++) {
        for (int i = 0; i < 480; i++) {
            double t = (double)(n * 480 + i) / 48000, life = fmod(t, 2.0);
            block[i * 2] = block[i * 2 + 1] = (int16_t)(8000 * exp(-life * 2) * sin(2 * M_PI * 110 * t));
        }
        micRingWrite(&g_ring, block, 480);
        usleep(200);
    }
    atomic_store(&g_captured, true);
    return NULL;
}

static void *listenThread(void *arg)
{
    (void)arg;
    while (!atomic_load(&g_captured))
        if (tunerStep(&g_tuner, &g_ring) == 0)
            usleep(500);
    return NULL;
}

static void tunerSide(void)
{
    for (int i = 0; !atomic_load(&g_captured); i++) {
        if (i % 2000 == 1999)
            tunerSetTarget(&g_tuner, i % 4000 == 3999 ? 0.0f : 110.0f);
        TunerReading r;
        while (tunerNext(&g_tuner, &r)) {
            g_readings++;
            g_steady += r.state == PLUCK_STEADY;
            g_errors += r.state == PLUCK_STEADY && fabs(1200 * log2(r.hz / 110)) > 30;
        }
        usleep(100);
    }
}

int main(void)
{
    pthread_t sound, live, capture, listen;
    engineInit(&g_engine);
    makeSongs();
    if (pthread_create(&sound, NULL, soundThread, NULL) || pthread_create(&live, NULL, liveThread, NULL))
        return 1;
    appSide();
    pthread_join(sound, NULL);
    pthread_join(live, NULL);
    midiFree(&g_songs[0]);  // The engine has stopped: neither is in use.
    midiFree(&g_songs[1]);
    micRingClear(&g_ring);
    tunerInit(&g_tuner);
    if (pthread_create(&capture, NULL, captureThread, NULL) || pthread_create(&listen, NULL, listenThread, NULL))
        return 1;
    tunerSide();
    pthread_join(capture, NULL);
    pthread_join(listen, NULL);
    printf("threads: %ld pulses, %ld readings (%ld steady), %ld errors\n", g_pulses, g_readings, g_steady, g_errors);
    return g_errors || !g_pulses || !g_readings;
}
