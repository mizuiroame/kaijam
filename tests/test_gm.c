// The instruments (gm.c) and the MIDI player: every program and drum sounds
// and ends, nothing is louder than it should be, and the song's events come
// at their exact samples, at any speed, after a jump, a pause or a loop.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "engine.h"
#include "gm.h"
#include "midi_build.h"
#include "midiplayer.h"

static GmSynth g_gm;
static Engine g_song_engine;
static MidiBuild g_build;

// Samples until it's silent (all voices off), up to most. Its loudest sample too.
static int untilSilent(GmSynth *s, int most, float *peak)
{
    float top = 0;
    int n = 0;
    for (; n < most && gmVoicesOn(s) > 0; n++) {
        float x = gmNext(s);
        if (!(fabsf(x) <= 100.0f))
            top = INFINITY;  // Not a number too.
        else if (fabsf(x) > top)
            top = fabsf(x);
    }
    if (peak)
        *peak = top;
    return n;
}

static void testEveryProgram(void)
{
    gmInit();
    int ended = 0, sounded = 0;
    for (int program = 0; program < 128; program++) {
        gmReset(&g_gm);
        gmMessage(&g_gm, 0xC0, (uint8_t)program, 0);
        gmNoteOn(&g_gm, 0, 60, 100);
        float loud = 0;
        for (int i = 0; i < GM_RATE / 2; i++)
            loud = fmaxf(loud, fabsf(gmNext(&g_gm)));
        sounded += loud > 0.05f && loud < 1.0f;
        gmNoteOff(&g_gm, 0, 60);
        float peak;
        ended += untilSilent(&g_gm, 3 * GM_RATE, &peak) < 3 * GM_RATE && peak < 1.0f;
    }
    CHECK(sounded == 128);
    CHECK(ended == 128);
}

static void testEveryDrum(void)
{
    int fine = 0;
    for (int kit = 0; kit < 2; kit++)
        for (int note = 0; note < 128; note++) {
            gmReset(&g_gm);
            gmMessage(&g_gm, 0xC9, kit ? GM_KIT_ELECTRONIC : 0, 0);
            gmNoteOn(&g_gm, 9, note, 127);
            float peak;
            int n = untilSilent(&g_gm, 10 * GM_RATE, &peak);  // A drum ends by itself.
            fine += n > 100 && n < 10 * GM_RATE && peak > 0.02f && peak < 1.0f;
        }
    CHECK(fine == 256);
}

// Zero crossings upward in a second: the pitch of a nearly pure sound.
static int crossings(GmSynth *s)
{
    float last = 0;
    int up = 0;
    for (int i = 0; i < GM_RATE; i++) {
        float x = gmNext(s);
        up += last < 0 && x >= 0;
        last = x;
    }
    return up;
}

static void testPitchAndBend(void)
{
    gmReset(&g_gm);
    gmMessage(&g_gm, 0xC0, 73, 0);  // Flute: nearly a sine.
    gmNoteOn(&g_gm, 0, 69, 100);
    for (int i = 0; i < GM_RATE / 10; i++)
        gmNext(&g_gm);
    int a4 = crossings(&g_gm);
    CHECK(abs(a4 - 440) <= 3);
    gmMessage(&g_gm, 0xE0, 0x7F, 0x7F);  // Two semitones up.
    int up = crossings(&g_gm);
    CHECK(abs(up - 494) <= 4);
}

static void testPedalAndMute(void)
{
    gmReset(&g_gm);
    gmMessage(&g_gm, 0xC0, 48, 0);  // Strings: they hold while the key is down.
    gmMessage(&g_gm, 0xB0, 64, 127);
    gmNoteOn(&g_gm, 0, 60, 100);
    gmNoteOff(&g_gm, 0, 60);
    CHECK(untilSilent(&g_gm, GM_RATE, NULL) == GM_RATE);  // The pedal holds it.
    gmMessage(&g_gm, 0xB0, 64, 0);
    CHECK(untilSilent(&g_gm, 3 * GM_RATE, NULL) < 3 * GM_RATE);
    g_gm.channels[0].muted = true;
    gmNoteOn(&g_gm, 0, 60, 100);
    CHECK(gmVoicesOn(&g_gm) == 0);
    // A piano note held down still dies away, as a piano's does.
    gmReset(&g_gm);
    gmNoteOn(&g_gm, 0, 72, 100);
    CHECK(untilSilent(&g_gm, 30 * GM_RATE, NULL) < 30 * GM_RATE);
}

// More notes than voices: the oldest give way, and it's never too loud.
static void testCrowd(void)
{
    gmReset(&g_gm);
    float peak = 0;
    for (int n = 0; n < 200; n++) {
        gmNoteOn(&g_gm, n % 16, 30 + n % 70, 127);
        for (int i = 0; i < 64; i++)
            peak = fmaxf(peak, fabsf(gmNext(&g_gm)));
    }
    CHECK(gmVoicesOn(&g_gm) <= GM_VOICES);
    CHECK(peak < 12.0f);  // The engine's knee bends what's over 0.9.
    gmRelease(&g_gm, ~0u);
    CHECK(untilSilent(&g_gm, GM_RATE / 2, NULL) < GM_RATE / 2);
}

// A scale (gm.h's test song): a program at 0, then 8 notes a quarter apart at 120 bpm.
static MidiSong scaleSong(void)
{
    MidiBuild *m = &g_build;
    mbHeader(m, 0, 1, 480);
    mbTrack(m);
    mbEvent(m, 0, 0xC0, 24, 0);
    for (int i = 0; i < 8; i++) {
        mbEvent(m, 0, 0x90, (uint8_t)(60 + i), 100);
        mbEvent(m, 480, 0x80, (uint8_t)(60 + i), 0);
    }
    mbEndTrack(m);
    MidiSong s;
    CHECK(midiParse(m->bytes, m->size, &s) == MIDI_OK);
    return s;
}

// The samples at which each event is given, from start, sample by sample.
static int eventFrames(MidiPlayer *p, uint64_t start, uint64_t frames, uint64_t *out, int most)
{
    int n = 0;
    for (uint64_t f = start; f < start + frames && n < most; f++) {
        uint32_t before = p->next;
        playerRun(p, f, &g_gm);
        uint32_t given = p->next >= before ? p->next - before : p->song->count - before + p->next;  // A loop wraps.
        for (uint32_t i = 0; i < given && n < most; i++)
            out[n++] = f;
        if (!p->playing)
            break;
    }
    return n;
}

static void testPlayerTiming(void)
{
    MidiSong song = scaleSong();
    MidiPlayer p;
    uint64_t at[32];
    gmReset(&g_gm);
    playerInit(&p);
    playerSetSong(&p, &song, &g_gm);
    playerPlay(&p, 1000);
    int n = eventFrames(&p, 1000, 5 * GM_RATE, at, 32);
    CHECK(n == 17 && at[0] == 1000 && at[1] == 1000 && at[2] == 1000 + 24000 && at[16] == 1000 + 8 * 24000);
    CHECK(!p.playing && playerPosition(&p, 999999) == song.length_us);
    CHECK(g_gm.channels[0].program == 24);
    // Twice as fast: half the samples.
    playerSetSpeed(&p, 2.0, 0);
    playerPlay(&p, 0);  // At the end: from the start.
    n = eventFrames(&p, 0, 5 * GM_RATE, at, 32);
    CHECK(n == 17 && at[2] == 12000 && at[16] == 96000);
    // Paused halfway, on again later: it goes on from where it was.
    playerSetSpeed(&p, 1.0, 0);
    playerPlay(&p, 0);
    n = eventFrames(&p, 0, 36000, at, 32);  // Up to 0.75 s: the first note and the second's on.
    CHECK(n == 4);
    playerPause(&p, 36000, &g_gm);
    CHECK(playerPosition(&p, 90000) == 750000);
    playerPlay(&p, 100000);
    n = eventFrames(&p, 100000, 20000, at, 32);
    CHECK(n == 2 && at[0] == 100000 + 12000);
    midiFree(&song);
}

static void testPlayerSeekAndLoop(void)
{
    MidiSong song = scaleSong();
    MidiPlayer p;
    uint64_t at[64];
    gmReset(&g_gm);
    playerInit(&p);
    playerSetSong(&p, &song, &g_gm);
    CHECK(g_gm.channels[0].program == 0);
    playerSeek(&p, 1250000, 0, &g_gm);  // Into the third note: the program is there; no note is.
    CHECK(g_gm.channels[0].program == 24 && gmVoicesOn(&g_gm) == 0);
    playerPlay(&p, 0);
    int n = eventFrames(&p, 0, GM_RATE, at, 64);
    CHECK(n >= 1 && at[0] == 12000);  // The third note's off, 0.25 s later.
    playerSeek(&p, 99999999, 0, &g_gm);  // Past the end: at the end.
    CHECK(playerPosition(&p, 0) == song.length_us);
    p.loop = true;
    playerSeek(&p, 3900000, 0, &g_gm);
    playerPlay(&p, 0);
    n = eventFrames(&p, 0, 2 * GM_RATE, at, 64);
    CHECK(p.playing && n >= 3 && at[0] == 4800 && at[1] == 4800 && at[2] == 4800);  // The end, then the start again.
    playerSetMuted(&p, 1, &g_gm);
    untilSilent(&g_gm, GM_RATE / 2, NULL);
    n = eventFrames(&p, 2 * GM_RATE, GM_RATE, at, 64);
    CHECK(n > 0 && gmVoicesOn(&g_gm) == 0);
    playerSetSong(&p, NULL, &g_gm);
    CHECK(p.song == NULL && p.muted == 0 && !p.playing);
    midiFree(&song);
}

static void send(EngineCommand c)
{
    CHECK(engineSend(&g_song_engine, ENGINE_FROM_APP, &c));
}

// Through the engine: the song is told by its commands, and it says where it is.
static void testEngineSong(void)
{
    static int16_t buffer[480 * 2];
    MidiSong song = scaleSong();
    engineInit(&g_song_engine);
    send((EngineCommand){.type = ENGINE_SONG, .song = &song});
    send((EngineCommand){.type = ENGINE_SONG_PLAY});
    send((EngineCommand){.type = ENGINE_PROBE, .at = 77});
    for (int i = 0; i < 100; i++)
        engineRender(&g_song_engine, buffer, 480);
    CHECK(atomic_load(&g_song_engine.song) == &song && atomic_load(&g_song_engine.song_playing));
    CHECK(atomic_load(&g_song_engine.song_us) == 1000000);
    CHECK(atomic_load(&g_song_engine.inst_voices_on) > 0);
    EngineProbe probe;
    CHECK(engineNextProbe(&g_song_engine, &probe) && probe.sent == 77 && probe.frame == 0);
    CHECK(!engineNextProbe(&g_song_engine, &probe));
    int loud = 0;
    for (int i = 0; i < 480; i++)
        loud += abs(buffer[i * 2]) > 100;
    CHECK(loud > 100);
    send((EngineCommand){.type = ENGINE_SONG_SPEED, .value = 0.5f});
    send((EngineCommand){.type = ENGINE_PROBE, .at = 78});
    for (int i = 0; i < 100; i++)
        engineRender(&g_song_engine, buffer, 480);
    CHECK(atomic_load(&g_song_engine.song_us) == 1500000);
    CHECK(engineNextProbe(&g_song_engine, &probe) && probe.sent == 78 && probe.frame == 48000);
    send((EngineCommand){.type = ENGINE_SILENCE});
    for (int i = 0; i < 20; i++)
        engineRender(&g_song_engine, buffer, 480);
    CHECK(!atomic_load(&g_song_engine.song_playing) && atomic_load(&g_song_engine.inst_voices_on) == 0);
    send((EngineCommand){.type = ENGINE_SONG, .song = NULL});
    engineRender(&g_song_engine, buffer, 480);
    CHECK(atomic_load(&g_song_engine.song) == NULL);  // Now the song can be freed.
    midiFree(&song);
    // The Piano's channel, as the live input plays it.
    EngineCommand on = {.type = ENGINE_NOTE_ON, .kind = GM_CH_PIANO, .id = 60, .accent = 100, .at = 1234};
    CHECK(engineSend(&g_song_engine, ENGINE_FROM_LIVE, &on));
    uint64_t at = atomic_load(&g_song_engine.frame);
    engineRender(&g_song_engine, buffer, 480);
    CHECK(atomic_load(&g_song_engine.inst_voices_on) == 1 && abs(buffer[400]) > 0);
    // A finger's note says when it was read, and the sample it starts at.
    CHECK(engineNextProbe(&g_song_engine, &probe) && probe.sent == 1234 && probe.frame == at);
    on.at = 0;  // The buttons' notes don't.
    CHECK(engineSend(&g_song_engine, ENGINE_FROM_LIVE, &on));
    engineRender(&g_song_engine, buffer, 480);
    CHECK(!engineNextProbe(&g_song_engine, &probe));
    send((EngineCommand){.type = ENGINE_KEYS_UP, .id = 1 << GM_CH_PIANO});
    for (int i = 0; i < 100; i++)
        engineRender(&g_song_engine, buffer, 480);
    CHECK(atomic_load(&g_song_engine.inst_voices_on) == 0);
}

// The Piano's pedal is its own channel's (16), not the song's first one.
static void testPianoPedal(void)
{
    static int16_t buffer[480 * 2];
    engineInit(&g_song_engine);
    send((EngineCommand){.type = ENGINE_PEDAL, .kind = GM_CH_PIANO, .id = 1});
    send((EngineCommand){.type = ENGINE_NOTE_ON, .kind = GM_CH_PIANO, .id = 60, .accent = 100});
    send((EngineCommand){.type = ENGINE_NOTE_OFF, .kind = GM_CH_PIANO, .id = 60});
    engineRender(&g_song_engine, buffer, 480);
    CHECK(g_song_engine.gm.channels[GM_CH_PIANO].sustain && !g_song_engine.gm.channels[0].sustain);
    for (int i = 0; i < 50; i++)  // Half a second: let go without the pedal, it would be silent.
        engineRender(&g_song_engine, buffer, 480);
    CHECK(atomic_load(&g_song_engine.inst_voices_on) == 1);  // Held by the pedal.
    send((EngineCommand){.type = ENGINE_PEDAL, .kind = GM_CH_PIANO, .id = 0});
    for (int i = 0; i < 300; i++)
        engineRender(&g_song_engine, buffer, 480);
    CHECK(atomic_load(&g_song_engine.inst_voices_on) == 0);
}

void testGm(void)
{
    testEveryProgram();
    testEveryDrum();
    testPitchAndBend();
    testPedalAndMute();
    testCrowd();
    testPlayerTiming();
    testPlayerSeekAndLoop();
    testEngineSong();
    testPianoPedal();
}
