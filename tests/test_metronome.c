// The metronome's timeline: where each pulse is over an hour at every tempo,
// changes while it runs, and the tempo of taps.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "metronome.h"
#include "taptempo.h"

#define HOUR_FRAMES (3600ull * METRO_RATE)

// An hour, asked for in buffers of size frames (0: random sizes). How many
// pulses were off by over half a sample, out of order, lost or doubled.
static long hourErrors(int bpm, int subdivision, int size, uint64_t start)
{
    Metronome m;
    metroInit(&m);
    MetroBar bar = {.beats = 4, .subdivision = subdivision, .accents = {3, 1, 1, 1}};
    metroSetBar(&m, &bar);
    metroSetBpm(&m, bpm);
    metroStart(&m, start);
    uint64_t n = 0, den = (uint64_t)bpm * (uint64_t)subdivision;
    long errors = 0;
    for (uint64_t at = start; at < start + HOUR_FRAMES;) {
        uint64_t until = at + (uint64_t)(size ? size : 1 + rand() % 2000);
        until = until > start + HOUR_FRAMES ? start + HOUR_FRAMES : until;
        MetroPulse p;
        while (metroNext(&m, until, &p)) {
            int64_t off = (int64_t)((p.frame - start) * den) - (int64_t)(n * 60 * METRO_RATE);
            if (2 * llabs(off) > (int64_t)den || p.frame < at || p.frame >= until ||
                p.sub != n % (uint64_t)subdivision || p.beat != n / (uint64_t)subdivision % 4)
                errors++;
            n++;
        }
        at = until;
    }
    return errors + labs((long)n - (long)(60 * den));
}

static void testHours(void)
{
    static const int SIZES[] = {480, 512, 1024, 0};
    long errors = 0;
    int runs = 0;
    for (int bpm = METRO_BPM_MIN; bpm <= METRO_BPM_MAX; bpm++)
        for (int s = 0; s < 4; s++, runs++)
            errors += hourErrors(bpm, 1 + (bpm + s) % METRO_SUBDIVISION_MAX, SIZES[s], (uint64_t)(rand() % 100000));
    printf("metronome: %d hours simulated (20-300 bpm, buffers 480, 512, 1024, random), %ld pulses wrong\n", runs, errors);
    CHECK(errors == 0);
}

static void testTempoChange(void)
{
    Metronome m;
    MetroPulse p;
    metroInit(&m);
    metroSetBpm(&m, 60);
    metroStart(&m, 1000);
    CHECK(metroNext(&m, 1001, &p) && p.frame == 1000 && p.beat == 0 && p.accent == METER_STRONG && p.bpm == 60);
    CHECK(!metroNext(&m, 49000, &p));
    metroSetBpm(&m, 120);  // Half a beat in: the next pulse stays where it was, then it's faster.
    CHECK(metroNext(&m, 49001, &p) && p.frame == 49000 && p.beat == 1 && p.bpm == 120);
    CHECK(metroNext(&m, 1u << 30, &p) && p.frame == 73000 && p.beat == 2);
    metroSetBpm(&m, 1000);  // Kept within what there is.
    CHECK(metroNext(&m, 1u << 30, &p) && p.bpm == METRO_BPM_MAX);
    metroSetBpm(&m, -5);
    CHECK(metroNext(&m, 1u << 30, &p) && p.bpm == METRO_BPM_MIN);
    // Changed at every pulse, as a button held: each interval is the new tempo's.
    uint64_t last = p.frame;
    for (int bpm = METRO_BPM_MIN; bpm < METRO_BPM_MAX; bpm++) {
        metroSetBpm(&m, bpm + 1);
        CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame - last == metroInterval(bpm, 1));
        last = p.frame;
    }
    metroStop(&m);
    CHECK(!metroNext(&m, UINT64_MAX, &p));
}

static void testBarChange(void)
{
    Metronome m;
    MetroPulse p;
    metroInit(&m);
    MetroBar bar = {.beats = 3, .subdivision = 2, .accents = {3, 2, 0}};
    metroSetBar(&m, &bar);
    metroSetBpm(&m, 60);
    metroStart(&m, 0);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 0 && p.sub == 0 && p.beats == 3 && p.subdivision == 2);
    bar = (MetroBar){.beats = 2, .subdivision = 3, .accents = {1, 1}};
    metroSetBar(&m, &bar);  // In the middle of a beat: its other eighth first.
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 24000 && p.sub == 1 && p.accent == METER_STRONG);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 48000 && p.sub == 0 && p.beat == 1 && p.subdivision == 3);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 64000 && p.sub == 1);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 80000 && p.sub == 2);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 96000 && p.beat == 0);
    // Fewer beats than the one it's on: back to the first.
    bar = (MetroBar){.beats = 16, .subdivision = 1};
    metroSetBar(&m, &bar);
    metroStart(&m, 0);
    for (int i = 0; i < 20; i++)
        CHECK(metroNext(&m, UINT64_MAX, &p) && p.beat == i % 16 && p.frame == (uint64_t)i * 48000);
    bar.beats = 1;
    metroSetBar(&m, &bar);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.beat == 0 && p.beats == 1);
    bar = (MetroBar){.beats = 99, .subdivision = 99};
    metroSetBar(&m, &bar);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.beats == METER_BEATS_MAX && p.subdivision == METRO_SUBDIVISION_MAX);
}

static void testMeters(void)
{
    for (int beats = -1; beats <= METER_BEATS_MAX + 1; beats++) {
        uint8_t accents[METER_BEATS_MAX];
        meterAccents(beats, accents);
        for (int b = 0; b < METER_BEATS_MAX; b++)
            CHECK(accents[b] < METER_ACCENTS && (b == 0) == (accents[b] == METER_STRONG));
    }
    static const int UNITS[] = {1, 2, 4, 8, 16};
    for (int i = 0; i < 5; i++) {
        CHECK(meterUnitValid(UNITS[i]) && meterStepUnit(UNITS[i], 1) == UNITS[(i + 1) % 5]);
        CHECK(meterStepUnit(UNITS[i], -1) == UNITS[(i + 4) % 5]);
    }
    CHECK(!meterUnitValid(0) && !meterUnitValid(3) && !meterUnitValid(32) && meterStepUnit(3, 1) == 8);
    char name[16];
    meterName((Meter){12, 8}, name, sizeof(name));
    CHECK(strcmp(name, "12/8") == 0);
    Meter m = {4, 4};
    for (int i = 0; i < METER_PRESETS; i++) {
        CHECK(meterPresetOf(meterPreset(i)) == i && meterUnitValid(meterPreset(i).unit));
        m = meterStepPreset(m, 1);
    }
    CHECK(m.beats == 4 && m.unit == 4);  // All the way around.
    CHECK(meterPresetOf((Meter){7, 16}) == -1 && meterStepPreset((Meter){7, 16}, 1).beats == 1);
    CHECK(meterStepPreset((Meter){7, 16}, -1).beats == 12 && meterPreset(99).beats == 4);
    CHECK(meterNextAccent(METER_STRONG) == METER_MEDIUM && meterNextAccent(METER_MEDIUM) == METER_NORMAL);
    CHECK(meterNextAccent(METER_NORMAL) == METER_SILENT && meterNextAccent(METER_SILENT) == METER_STRONG);
    CHECK(meterNextAccent(77) == METER_STRONG && meterNextAccent(-1) == METER_STRONG);
}

// The marking under the tempo: each range, its ends included.
static void testTempoNames(void)
{
    CHECK(!strcmp(metroTempoName(20), "Grave") && !strcmp(metroTempoName(39), "Grave"));
    CHECK(!strcmp(metroTempoName(40), "Largo") && !strcmp(metroTempoName(72), "Adagio"));
    CHECK(!strcmp(metroTempoName(107), "Andante") && !strcmp(metroTempoName(108), "Moderato"));
    CHECK(!strcmp(metroTempoName(120), "Allegro") && !strcmp(metroTempoName(176), "Vivace"));
    CHECK(!strcmp(metroTempoName(199), "Presto") && !strcmp(metroTempoName(300), "Prestissimo"));
    for (int bpm = METRO_BPM_MIN - 5; bpm <= METRO_BPM_MAX + 5; bpm++)
        CHECK(metroTempoName(bpm)[0]);
}

void testMetronome(void)
{
    testTempoNames();
    testMeters();
    testTempoChange();
    testBarChange();
    testHours();
}

// Taps at bpm, each up to jitter_ms early or late. The tempo read after count of them.
static int tapped(int bpm, int count, int jitter_ms)
{
    TapTempo t;
    tapReset(&t);
    int read = 0;
    for (int i = 0; i < count; i++) {
        int64_t at = 5000000000ll + (int64_t)i * 60000000000ll / bpm;
        read = tapAdd(&t, (uint64_t)(at + (jitter_ms ? (rand() % (2 * jitter_ms + 1) - jitter_ms) * 1000000ll : 0)));
    }
    return read;
}

void testTapTempo(void)
{
    for (int bpm = METRO_BPM_MIN; bpm <= METRO_BPM_MAX; bpm++) {
        CHECK(tapped(bpm, 1, 0) == 0);
        CHECK(tapped(bpm, 2, 0) == bpm);
        CHECK(tapped(bpm, 20, 0) == bpm);
    }
    for (int bpm = 40; bpm <= 160; bpm++)
        CHECK(abs(tapped(bpm, 9, 10) - bpm) <= bpm / 20 + 1);  // A hand that's 10 ms off.
    TapTempo t;
    tapReset(&t);
    CHECK(tapAdd(&t, 1000000000ull) == 0 && tapAdd(&t, 1500000000ull) == 120);
    CHECK(tapAdd(&t, 1550000000ull) == 120);  // A bounce isn't a tap.
    CHECK(tapAdd(&t, 2000000000ull) == 120);
    CHECK(tapAdd(&t, 9000000000ull) == 0 && tapAdd(&t, 10000000000ull) == 60);  // After a pause it starts again.
    CHECK(tapAdd(&t, 11000000000ull) == 60 && tapAdd(&t, 11300000000ull) == 60);  // One wrong tap isn't the median.
    CHECK(tapAdd(&t, 5ull) == 0);  // The clock back: starts again.
    tapReset(&t);
    CHECK(tapAdd(&t, 1000000000ull) == 0 && tapAdd(&t, 1120000000ull) == METRO_BPM_MAX);  // Kept within what there is.
}
