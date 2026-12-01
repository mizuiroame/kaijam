// The light of the beat, taps read live, notes and tunings, and the
// microphone's ring.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "beatlight.h"
#include "check.h"
#include "lang.h"
#include "livetap.h"
#include "micring.h"
#include "playclock.h"
#include "tuning.h"

void testBeatLight(void)
{
    BeatLight b;
    BeatShown s;
    beatLightReset(&b);
    CHECK(!beatLightAt(&b, 1000, 0, &s));
    for (int i = 0; i < 100; i++) {  // 120 bpm, 4 beats.
        MetroPulse p = {.frame = 10000 + (uint64_t)i * 24000, .beat = (uint8_t)(i % 4), .accent = METER_NORMAL,
                        .beats = 4, .subdivision = 1, .bpm = 120};
        beatLightPush(&b, &p);
    }
    int64_t newest = 10000 + 99 * 24000;
    CHECK(!beatLightAt(&b, 9000, 0, &s));  // Before what's kept.
    CHECK(beatLightAt(&b, newest, 0, &s) && s.beat == 3 && s.age == 0);
    CHECK(beatLightAt(&b, newest - 1, 0, &s) && s.beat == 2 && s.age == 23999);
    CHECK(beatLightAt(&b, newest + 4800, 4800, &s) && s.beat == 3 && s.age == 0);  // 100 ms late.
    CHECK(beatLightAt(&b, newest + 4799, 4800, &s) && s.beat == 2);
    CHECK(beatLightAt(&b, newest - 4800, -4800, &s) && s.beat == 3 && s.age == 0);  // Early.
    CHECK(beatLightAt(&b, newest + 24000 - 4800, -4800, &s) && s.beat == 0 && s.age == 0);  // Not rendered yet.
    CHECK(beatLightAt(&b, newest + 23000, 0, &s) && s.beat == 3);  // Not early: only those rendered.
    PlayClock clock = {.frame = 96000, .tick_ns = 1000000000ull, .buffer = 480};
    CHECK(playClockHeard(&clock, 1000000000ull) == 96000 && playClockHeard(&clock, 1010000000ull) == 96480);
    CHECK(playClockHeard(&clock, 900000000ull) == 96000);
    CHECK(playClockHeard(&clock, 1100000000ull) == 96960 && playClockHeard(&clock, UINT64_MAX) == 96960);
    static SharedClock shared;
    sharedClockSet(&shared, &clock);
    clock = sharedClockGet(&shared);
    CHECK(clock.frame == 96000 && clock.tick_ns == 1000000000ull && clock.buffer == 480);
}

void testLiveTap(void)
{
    LiveTap t = {0};
    LiveZone zone = {.x = 100, .y = 200, .w = 50, .h = 40, .buttons = 8}, none = {0};
    LiveFinger in = {7, 120, 220}, out = {8, 10, 10}, in2 = {9, 149, 239}, edge = {10, 150, 220};
    CHECK(liveTapUpdate(&t, &zone, &in, 1, 0) == 1);
    CHECK(liveTapUpdate(&t, &zone, &in, 1, 0) == 0);  // Still down.
    CHECK(liveTapUpdate(&t, &zone, (LiveFinger[]){in, out, in2}, 3, 0) == 1);  // Another finger.
    CHECK(liveTapUpdate(&t, &zone, NULL, 0, 0) == 0);
    CHECK(liveTapUpdate(&t, &zone, (LiveFinger[]){in, in2}, 2, 0) == 2);
    CHECK(liveTapUpdate(&t, &zone, &edge, 1, 0) == 0);
    LiveFinger slid = {10, 120, 220};  // Into the zone: it came down elsewhere.
    CHECK(liveTapUpdate(&t, &zone, &slid, 1, 0) == 0);
    CHECK(liveTapUpdate(&t, &zone, NULL, 0, 8) == 1 && liveTapUpdate(&t, &zone, NULL, 0, 8) == 0);  // The button,
    CHECK(liveTapUpdate(&t, &zone, NULL, 0, 4) == 0 && liveTapUpdate(&t, &zone, NULL, 0, 12) == 1);  // and others.
    CHECK(liveTapUpdate(&t, &none, &in, 1, 0xFF) == 0);
    CHECK(liveTapUpdate(&t, &zone, &in, 1, 0xFF) == 0);  // Held since before the zone was there.
    LiveFinger many[40];
    for (int i = 0; i < 40; i++)
        many[i] = (LiveFinger){(uint32_t)(100 + i), 120, 220};
    CHECK(liveTapUpdate(&t, &zone, many, 40, 0) == LIVE_FINGERS && t.most_fingers == LIVE_FINGERS);
    CHECK(liveTapUpdate(&t, &zone, many, -3, 0) == 0);
    LiveZone back;
    liveZoneUnpack(liveZonePack(&zone), &back);
    CHECK(back.x == 100 && back.y == 200 && back.w == 50 && back.h == 40);
    liveZoneUnpack(liveZonePack(&(LiveZone){-5, 0, 1280, 720, 0}), &back);
    CHECK(back.x == 0 && back.y == 0 && back.w == 1280 && back.h == 720);
}

static bool named(int note, int names, bool octave, const char *expected)
{
    char out[16];
    tuningNoteName(note, names, octave, out, sizeof(out));
    return strcmp(out, expected) == 0;
}

void testTuning(void)
{
    CHECK(fabs(tuningHz(69, 440, 0) - 440) < 1e-9 && fabs(tuningHz(40, 440, 0) - 82.4069) < 0.0001);
    CHECK(fabs(tuningHz(69, 415, 0) - 415) < 1e-9 && fabs(1200 * log2(tuningHz(69, 440, 25) / 440) - 2.5) < 1e-6);
    CHECK(named(60, NOTES_LETTERS, true, "C4") && named(61, NOTES_SOLFEGE, true, "Do#4"));
    CHECK(named(24, NOTES_LETTERS, true, "C1") && named(71, NOTES_SOLFEGE, false, "Si") && named(-1, 0, true, "B-2"));
    double c;
    for (int note = TUNING_NOTE_MIN; note <= TUNING_NOTE_MAX; note++)
        for (int off = -45; off <= 45; off += 15) {
            double hz = tuningHz(note, 442, -7) * pow(2, off / 1200.0);
            CHECK(tuningNearest(hz, 442, -7, &c) == note && fabs(c - off) < 0.001);
        }
    CHECK(tuningNearest(0, 440, 0, &c) == 69 && c == 0);
    Tuning custom = {5, {40, 45, 50, 55, 59}};
    for (int i = -1; i <= INSTRUMENT_COUNT; i++) {
        Tuning t = instrumentTuning(i, &custom);
        CHECK(t.count <= TUNING_STRINGS_MAX && instrumentName(i)[0]);
        CHECK((t.count == 0) == (i <= INSTRUMENT_CHROMATIC || i >= INSTRUMENT_COUNT));
        for (int s = 0; s < t.count; s++)
            CHECK(t.notes[s] == tuningClampNote(t.notes[s]));
    }
    Tuning guitar = instrumentTuning(INSTRUMENT_GUITAR, &custom);
    CHECK(tuningNearestString(&guitar, 112, 440, 0, 150, &c) == 1 && fabs(c - 1200 * log2(112 / 110.0)) < 0.01);
    CHECK(tuningNearestString(&guitar, 660.62, 440, 0, 150, &c) == -1);  // E2's overtone isn't E4.
    CHECK(tuningNearestString(&guitar, 0, 440, 0, 150, &c) == -1);
    CHECK(tuningClampNote(5) == TUNING_NOTE_MIN && tuningClampNote(200) == TUNING_NOTE_MAX);
    CHECK(tuningNoteOfClass(60, 0) == 60 && tuningNoteOfClass(60, 11) == 59 && tuningNoteOfClass(60, 4) == 64);
    CHECK(tuningNoteOfClass(TUNING_NOTE_MAX, 1) == 97 && tuningNoteOfClass(TUNING_NOTE_MIN, 11) == 35);
}

void testMicRing(void)
{
    static MicRing r;
    static int16_t block[2 * 1000];
    static float out[8192];
    micRingClear(&r);
    CHECK(micRingWritten(&r) == 0 && !micRingRead(&r, 1, out, 1) && micRingRead(&r, 0, out, 0));
    for (int n = 0; n < 200; n++) {
        for (int i = 0; i < 1000; i++)
            block[i * 2] = block[i * 2 + 1] = (int16_t)((n * 1000 + i) % 30000);
        micRingWrite(&r, block, 1000);
    }
    CHECK(micRingWritten(&r) == 200000 && micRingRead(&r, 200000, out, 8192));
    bool right = true;
    for (int i = 0; i < 8192; i++)
        right = right && lrintf(out[i] * 32768) == (200000 - 8192 + i) % 30000;
    CHECK(right);
    CHECK(!micRingRead(&r, 200001, out, 10));                          // Not there yet.
    CHECK(!micRingRead(&r, 200000 - MIC_RING + 5, out, 10));           // Written over.
    CHECK(micRingRead(&r, 200000 - MIC_RING + 10, out, 10));
    CHECK(!micRingRead(&r, 200000, out, -1));
    for (int i = 0; i < 1000; i++)
        block[i * 2] = INT16_MIN, block[i * 2 + 1] = INT16_MIN;
    micRingWrite(&r, block, 1000);
    CHECK(micRingRead(&r, 201000, out, 1) && out[0] == -1.0f);
    micRingClear(&r);
    bool wiped = micRingWritten(&r) == 0;
    for (int i = 0; i < MIC_RING; i++)
        wiped = wiped && atomic_load(&r.samples[i]) == 0.0f;
    CHECK(wiped);
}
