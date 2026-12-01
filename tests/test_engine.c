// The engine's sound, sample by sample: clicks where they belong, no jumps or
// clipping, its 32 voices, and its queues.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "engine.h"

#define SECOND ENGINE_RATE

static Engine g_engine;
static int16_t g_out[SECOND * 2 * 20];

static void send(EngineCommand c)
{
    CHECK(engineSend(&g_engine, ENGINE_FROM_APP, &c));
}

// Renders frames into g_out in buffers of size (0: random). Left and right are the same.
static void render(int frames, int size)
{
    for (int at = 0; at < frames;) {
        int n = size ? size : 1 + rand() % 1500;
        n = n > frames - at ? frames - at : n;
        engineRender(&g_engine, g_out + at * 2, n);
        at += n;
    }
}

static int peak(int from, int to)
{
    int most = 0;
    for (int i = from; i < to; i++)
        most = abs(g_out[i * 2]) > most ? abs(g_out[i * 2]) : most;
    return most;
}

static int biggestStep(int from, int to)
{
    int most = 0;
    for (int i = from + 1; i < to; i++) {
        int step = abs(g_out[i * 2] - g_out[i * 2 - 2]);
        most = step > most ? step : most;
    }
    return most;
}

// Each click's first sample that sounds is the pulse's own, whatever the buffers.
static void testClickPlaces(int size)
{
    engineInit(&g_engine);
    send((EngineCommand){.type = ENGINE_METRO_BPM, .id = 97});
    render(777, size);  // Some silence first.
    CHECK(peak(0, 777) == 0);
    uint64_t start = 777;
    send((EngineCommand){.type = ENGINE_METRO_START});
    render(10 * SECOND, size);
    MetroPulse p;
    int pulses = 0, wrong = 0;
    while (engineNextPulse(&g_engine, &p)) {
        int at = (int)(p.frame - start);
        uint64_t expected = metroPulseFrame(start, (uint64_t)pulses, 97, 1);
        bool first_sounds = g_out[at * 2] != 0;
        bool quiet_before = at < 100 || peak(at - 100, at) == 0;
        if (p.frame != expected || !first_sounds || !quiet_before)
            wrong++;
        pulses++;
    }
    CHECK(pulses == 17 && wrong == 0);
    CHECK(atomic_load(&g_engine.metro_running));
    send((EngineCommand){.type = ENGINE_METRO_STOP});
    render(SECOND, size);
    CHECK(!atomic_load(&g_engine.metro_running) && peak(SECOND / 2, SECOND) == 0);
    CHECK(atomic_load(&g_engine.voices_on) == 0);
}

// The wav made offline: an hour of 120 bpm is checked by its sound for the
// first 20 s only (the timeline's hour is in test_metronome.c).
static void testSilentBeats(void)
{
    engineInit(&g_engine);
    MetroBar bar = {.beats = 2, .subdivision = 1, .accents = {METER_STRONG, METER_SILENT}};
    send((EngineCommand){.type = ENGINE_METRO_BAR, .bar = bar});
    send((EngineCommand){.type = ENGINE_METRO_BPM, .id = 60});
    send((EngineCommand){.type = ENGINE_METRO_START});
    render(2 * SECOND, 480);
    CHECK(peak(0, 2000) > 10000 && peak(SECOND, 2 * SECOND) == 0);
    MetroPulse p;
    CHECK(engineNextPulse(&g_engine, &p) && engineNextPulse(&g_engine, &p) && p.accent == METER_SILENT);
}

static void testToneEdges(int wave, int limit)
{
    engineInit(&g_engine);
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = wave, .value = 440});
    render(SECOND, 480);
    int loud = peak(SECOND / 10, SECOND);
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = wave, .value = 880});  // Retuned.
    render(SECOND / 2, 480);
    CHECK(biggestStep(0, SECOND / 2) < 2 * limit);
    CHECK(atomic_load(&g_engine.voices_on) == 1);
    send((EngineCommand){.type = ENGINE_TONE_OFF, .id = 1});
    render(SECOND / 2, 480);
    CHECK(loud > 5000 && biggestStep(0, SECOND / 2) < 2 * limit && peak(SECOND / 10, SECOND / 2) == 0);
    CHECK(atomic_load(&g_engine.voices_on) == 0);
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = wave, .value = 440});
    render(SECOND * 13, 480);  // The fork is struck again at 6 and 12 s.
    CHECK(biggestStep(0, SECOND * 13) < limit);
    if (wave == WAVE_FORK) {
        CHECK(peak(SECOND * 11 / 2, SECOND * 6 - 480) < peak(0, SECOND) / 4);
        CHECK(peak(SECOND * 6, SECOND * 13 / 2) > peak(0, SECOND) * 3 / 4);
    }
}

// The tone's frequency, by its phase over ten seconds.
static void testToneFrequency(void)
{
    for (int i = 0; i < 4; i++) {
        double hz = (double[]){27.5, 82.4069, 440, 4186.01}[i];
        engineInit(&g_engine);
        send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = WAVE_SINE, .value = (float)hz});
        render(11 * SECOND, 480);
        double phase[2];
        for (int w = 0; w < 2; w++) {
            double a = 0, b = 0;
            int from = SECOND + w * 9 * SECOND;
            for (int k = 0; k < SECOND; k++) {
                double t = 2 * M_PI * hz * (from + k) / ENGINE_RATE;
                a += g_out[(from + k) * 2] * cos(t);
                b += g_out[(from + k) * 2] * sin(t);
            }
            phase[w] = atan2(a, b);
        }
        double off = remainder(phase[1] - phase[0], 2 * M_PI) / (2 * M_PI * 9);  // In hertz.
        CHECK(fabs(1200 * log2((hz + off) / hz)) < 0.02);
    }
}

// The share of a tone's power in its harmonics over hz, by correlating with each.
static double shareOver(double note, double hz)
{
    double over = 0, all = 0;
    for (int k = 1; k <= 80 && k * note < ENGINE_RATE / 2.2; k++) {
        double a = 0, b = 0;
        for (int i = 0; i < SECOND; i++) {
            double t = 2 * M_PI * note * k * i / ENGINE_RATE;
            a += g_out[(SECOND + i) * 2] * cos(t);
            b += g_out[(SECOND + i) * 2] * sin(t);
        }
        all += a * a + b * b;
        over += k * note >= hz ? a * a + b * b : 0;
    }
    return all > 0 ? over / all : 0;
}

static double playedShare(int wave, double note, double hz)
{
    engineInit(&g_engine);
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = wave, .value = (float)note});
    render(2 * SECOND, 480);
    return shareOver(note, hz);
}

// Low notes: the full sound is in harmonics a small speaker gives (over 250
// Hz); the others aren't. It never clips, alone or with the metronome.
static void testLowNotes(void)
{
    static const double NOTES[] = {33, 41, 55, 65, 82, 98, 123};  // Whole hertz: a second holds whole cycles.
    double least = 1, most_other = 0;
    int loudest = 0, biggest = 0;
    for (int i = 0; i < 7; i++) {
        least = fmin(least, playedShare(WAVE_FULL, NOTES[i], 250));
        loudest = peak(0, 2 * SECOND) > loudest ? peak(0, 2 * SECOND) : loudest;
        biggest = biggestStep(0, 2 * SECOND) > biggest ? biggestStep(0, 2 * SECOND) : biggest;
        if (NOTES[i] >= 100)
            continue;
        most_other = fmax(most_other, playedShare(WAVE_SINE, NOTES[i], 250));
        most_other = fmax(most_other, playedShare(WAVE_TRIANGLE, NOTES[i], 250));
        most_other = fmax(most_other, playedShare(WAVE_FORK, NOTES[i], 250));
    }
    printf("low notes: over 250 Hz, at least %.0f%% of the full sound and at most %.1f%% of the others; peak %d of 32767\n",
           100 * least, 100 * most_other, loudest);
    CHECK(least > 0.5 && most_other < 0.05 && loudest < 16000 && loudest > 10000);
    CHECK(playedShare(WAVE_SINE, 65, 130) < 0.0001);  // Pure is pure.
    CHECK(playedShare(WAVE_FULL, 65, 4200) < 0.0001);  // Nothing over where they end.
    send((EngineCommand){.type = ENGINE_CLICK_VOLUME, .value = 0.8f});  // As they start in Settings.
    send((EngineCommand){.type = ENGINE_TONE_VOLUME, .value = 0.7f});
    render(SECOND, 480);
    send((EngineCommand){.type = ENGINE_METRO_BPM, .id = 300});
    send((EngineCommand){.type = ENGINE_METRO_START});
    render(4 * SECOND, 480);
    CHECK(peak(0, 4 * SECOND) < 32500 && peak(0, 4 * SECOND) > 15000);
    send((EngineCommand){.type = ENGINE_METRO_STOP});
    send((EngineCommand){.type = ENGINE_TONE_VOLUME, .value = 1});
    for (int note = 24; note <= 108; note++) {  // Every note, gliding from one to the next.
        double hz = 440 * pow(2, (note - 69) / 12.0);
        send((EngineCommand){.type = ENGINE_TONE_ON, .id = 7, .kind = WAVE_FULL, .value = (float)hz});
        render(4800, 480);
        CHECK(peak(0, 4800) < 32767);
    }
}

// How loud the second before is, as heard through a small speaker (under 500
// Hz it falls 12 dB an octave) by an ear (the A curve). In dB.
static double heardDb(int note_hz)
{
    double power = 0;
    for (int k = 1; k * note_hz < 5000; k++) {  // They end at 4000 Hz.
        double a = 0, b = 0, f = k * note_hz, f2 = f * f;
        for (int i = 0; i < SECOND; i++) {
            double t = 2 * M_PI * f * i / ENGINE_RATE;
            a += g_out[(SECOND + i) * 2] * cos(t);
            b += g_out[(SECOND + i) * 2] * sin(t);
        }
        double curve = 1.2589 * 12194.0 * 12194.0 * f2 * f2 /
                       ((f2 + 424.36) * sqrt((f2 + 11599.3) * (f2 + 544496.4)) * (f2 + 12194.0 * 12194.0));
        power += (a * a + b * b) / ((double)SECOND * SECOND) * 2 * curve * curve / (1 + pow(500 / f, 4));
    }
    return 10 * log10(power + 1e-9) - 20 * log10(32768);
}

// Automatic is as loud on every note, with no note lost between a full one
// and a pure one, whatever note it comes from while it plays.
static void testEvenLoudness(void)
{
    double least = 99, most = -99, gap = 0, before = 0, pure = 99;
    for (int note = 28; note <= 96; note += 2) {
        int hz = (int)lround(440 * pow(2, (note - 69) / 12.0));
        engineInit(&g_engine);
        send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = WAVE_BLEND, .value = note % 4 ? 82 : 600});
        render(4800, 480);
        send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = WAVE_BLEND, .value = (float)hz});
        render(2 * SECOND, 480);
        double db = heardDb(hz);
        CHECK(peak(SECOND, 2 * SECOND) < 24000);
        least = fmin(least, db);
        most = fmax(most, db);
        gap = note > 28 ? fmax(gap, fabs(db - before)) : 0;
        before = db;
        if (note >= 48 && note <= 69) {
            engineInit(&g_engine);
            send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = WAVE_SINE, .value = (float)hz});
            render(2 * SECOND, 480);
            pure = fmin(pure, heardDb(hz));
        }
    }
    printf("automatic, E1 to C7 as heard: %.1f to %.1f dB, biggest change over two semitones %.1f dB; pure, C3 to A4, at least "
           "%.1f dB\n", least, most, gap, pure);
    CHECK(most - least < 6 && gap < 2);
}

// The plain level of every note and sound: none is lost, alone or reached from the one before.
static void testEveryNote(void)
{
    for (int wave = 0; wave < WAVE_COUNT; wave++) {
        engineInit(&g_engine);
        for (int note = 21; note <= 108; note++) {
            send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = wave, .value = (float)(440 * pow(2, (note - 69) / 12.0))});
            render(SECOND / 4, 480);
            double power = 0;
            for (int i = SECOND / 8; i < SECOND / 4; i++)
                power += (double)g_out[i * 2] * g_out[i * 2];
            CHECK(10 * log10(power / (SECOND / 8)) - 20 * log10(32768) > -26);
            CHECK(atomic_load(&g_engine.voices_on) == 1);
        }
    }
}

// From the full sound to the pure one and back: no jump.
static void testSoundChanges(void)
{
    engineInit(&g_engine);
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = WAVE_FULL, .value = 82});
    render(SECOND, 480);
    int full = biggestStep(SECOND / 2, SECOND);
    for (int i = 0; i < 6; i++) {
        send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = i % 2 ? WAVE_FULL : WAVE_SINE, .value = i % 2 ? 82 : 440});
        int16_t before = g_out[(SECOND - 1) * 2];
        render(SECOND, 480);
        CHECK(abs(g_out[0] - before) < full + 900 && biggestStep(0, SECOND) < full + 900);
        CHECK(atomic_load(&g_engine.voices_on) == 1);
    }
}

static void testLoudness(void)
{
    engineInit(&g_engine);
    for (int i = 0; i < 40; i++)  // More than there are voices, all together and loud.
        send((EngineCommand){.type = ENGINE_TONE_ON, .id = i, .kind = WAVE_TRIANGLE, .value = 110.0f + 3 * (float)i});
    render(2 * SECOND, 480);
    CHECK(atomic_load(&g_engine.voices_on) == ENGINE_VOICES);
    CHECK(peak(0, 2 * SECOND) <= 32767);
    bool wrapped = false;
    for (int i = 1; i < 2 * SECOND; i++)
        wrapped |= abs(g_out[i * 2] - g_out[i * 2 - 2]) > 40000;
    CHECK(!wrapped);
    send((EngineCommand){.type = ENGINE_SILENCE});
    render(SECOND, 480);
    CHECK(peak(SECOND / 10, SECOND) == 0 && atomic_load(&g_engine.voices_on) == 0);
}

// With every voice playing, one more takes the oldest's place without a jump.
static void testStealing(void)
{
    engineInit(&g_engine);
    for (int i = 0; i < ENGINE_VOICES; i++)
        send((EngineCommand){.type = ENGINE_TONE_ON, .id = i, .kind = WAVE_SINE, .value = 100});
    send((EngineCommand){.type = ENGINE_TONE_VOLUME, .value = 0.05f});
    render(SECOND, 480);
    int step = biggestStep(SECOND / 2, SECOND);
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 100, .kind = WAVE_SINE, .value = 101});
    int16_t before = g_out[(SECOND - 1) * 2];
    render(SECOND, 480);
    int join = abs(g_out[0] - before);
    CHECK(biggestStep(0, SECOND) < step * 2 + 20 && join < step * 2 + 20);
    CHECK(atomic_load(&g_engine.voices_on) == ENGINE_VOICES);
    // A click, or a tone fading out, gives its place before a tone that's held.
    send((EngineCommand){.type = ENGINE_TONE_OFF, .id = 20});
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 101, .kind = WAVE_SINE, .value = 100});
    render(480, 480);
    int held = 0;
    for (int i = 0; i < ENGINE_VOICES; i++)
        held += g_engine.voices[i].type == VOICE_TONE && !g_engine.voices[i].releasing;
    CHECK(held == ENGINE_VOICES);
}

static void testClickSounds(void)
{
    for (int kind = 0; kind < CLICK_COUNT; kind++) {
        int loud[METER_ACCENTS] = {0};
        for (int accent = 0; accent < METER_ACCENTS; accent++) {
            engineInit(&g_engine);
            send((EngineCommand){.type = ENGINE_CLICK, .kind = kind, .accent = accent});
            render(SECOND, 480);
            loud[accent] = peak(0, SECOND);
            CHECK(peak(SECOND * 3 / 4, SECOND) == 0 && atomic_load(&g_engine.voices_on) == 0);
        }
        CHECK(loud[0] == 0 && loud[1] > 4000 && loud[2] > loud[1] && loud[3] > loud[2] && loud[3] < 32767);
    }
    engineInit(&g_engine);  // Off by volume.
    send((EngineCommand){.type = ENGINE_CLICK_VOLUME, .value = 0});
    render(SECOND, 480);
    send((EngineCommand){.type = ENGINE_CLICK, .kind = CLICK_WOOD, .accent = METER_STRONG});
    render(SECOND, 480);
    CHECK(peak(0, SECOND) <= 1);
}

static void testBadCommands(void)
{
    engineInit(&g_engine);
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = 99, .value = 440});
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 2, .value = 0});
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 3, .value = -5});
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 4, .value = 30000});
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 5, .value = NAN});
    send((EngineCommand){.type = ENGINE_TONE_OFF, .id = 50});
    send((EngineCommand){.type = ENGINE_CLICK, .kind = -3, .accent = 55});
    send((EngineCommand){.type = ENGINE_CLICK_VOLUME, .value = NAN});
    send((EngineCommand){.type = ENGINE_TONE_VOLUME, .value = 50});
    render(SECOND, 480);
    CHECK(atomic_load(&g_engine.voices_on) == 1 && peak(0, SECOND) < 32768);
    EngineCommand c = {.type = ENGINE_METRO_STOP};
    int sent = 0;
    while (engineSend(&g_engine, ENGINE_FROM_LIVE, &c))
        sent++;
    CHECK(sent == ENGINE_QUEUE);  // Full: refused, not overwritten.
    render(480, 480);
    CHECK(engineSend(&g_engine, ENGINE_FROM_LIVE, &c));
}

// Nobody takes the pulses: the sound goes on.
static void testPulsesFull(void)
{
    engineInit(&g_engine);
    MetroBar bar = {.beats = 4, .subdivision = 4, .accents = {3, 1, 1, 1}};
    send((EngineCommand){.type = ENGINE_METRO_BAR, .bar = bar});
    send((EngineCommand){.type = ENGINE_METRO_BPM, .id = 300});
    send((EngineCommand){.type = ENGINE_METRO_START});
    render(18 * SECOND, 480);
    CHECK(peak(17 * SECOND, 18 * SECOND) > 3000);
    MetroPulse p;
    int n = 0;
    while (engineNextPulse(&g_engine, &p))
        n++;
    CHECK(n == ENGINE_PULSES);
}

void testEngine(void)
{
    static const int SIZES[] = {480, 1024, 1, 0};
    for (int i = 0; i < 4; i++)
        testClickPlaces(SIZES[i]);
    testSilentBeats();
    testToneEdges(WAVE_SINE, 2000);
    testToneEdges(WAVE_TRIANGLE, 2500);
    testToneEdges(WAVE_FORK, 4000);
    testToneEdges(WAVE_FULL, 9000);
    testToneEdges(WAVE_BLEND, 9000);
    testToneFrequency();
    testLowNotes();
    testSoundChanges();
    testEvenLoudness();
    testEveryNote();
    testLoudness();
    testStealing();
    testClickSounds();
    testBadCommands();
    testPulsesFull();
}

void testSpsc(void)
{
    static int room[8];
    Spsc q;
    spscInit(&q, room, sizeof(int), 8);
    int v, next = 0, expected = 0;
    CHECK(!spscPop(&q, &v));
    for (int round = 0; round < 1000; round++) {
        for (int n = rand() % 12; n > 0; n--)
            if (spscPush(&q, &next))
                next++;
        for (int n = rand() % 12; n > 0 && spscPop(&q, &v); n--)
            CHECK(v == expected++);
        CHECK(next - expected <= 8);
    }
    atomic_store(&q.head, UINT32_MAX - 3);  // Past the counters' end.
    atomic_store(&q.tail, UINT32_MAX - 3);
    for (int i = 0; i < 8; i++)
        CHECK(spscPush(&q, &i));
    CHECK(!spscPush(&q, &v));
    for (int i = 0; i < 8; i++)
        CHECK(spscPop(&q, &v) && v == i);
    CHECK(!spscPop(&q, &v));
}
