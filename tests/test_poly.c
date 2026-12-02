// Polyrhythms: so many even clicks across the bar against its beats (3:2,
// 4:3...), sample-exact, in the Subdivision control's choices, and saved.
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "engine.h"
#include "practice.h"
#include "setups.h"

static void testFits(void)
{
    CHECK(metroCrossFits(3, 2) && metroCrossFits(4, 3) && metroCrossFits(2, 3) && metroCrossFits(5, 4));
    CHECK(!metroCrossFits(2, 4) && !metroCrossFits(4, 2) && !metroCrossFits(3, 3) && !metroCrossFits(1, 3));
    CHECK(!metroCrossFits(METRO_CROSS_MAX + 1, 2) && !metroCrossFits(3, 1) && !metroCrossFits(0, 2));
}

// Each pulse of a bar at 60 bpm: the beats where they always are, and the
// cross clicks evenly across the bar.
static void checkBar(int beats, int cross)
{
    Metronome m;
    metroInit(&m);
    MetroBar bar = {.beats = beats, .subdivision = 2, .cross = cross};
    meterAccents(beats, bar.accents);
    metroSetBar(&m, &bar);
    metroSetBpm(&m, 60);
    metroStart(&m, 0);
    uint64_t bar_frames = (uint64_t)beats * 48000;
    int beat_count = 0, cross_count = 0;
    MetroPulse p;
    while (metroNext(&m, bar_frames * 3, &p)) {
        uint64_t in_bar = p.frame % bar_frames;
        CHECK(p.cross == cross && p.subdivision == cross);
        if (p.sub == 0) {
            CHECK(in_bar == (uint64_t)p.beat * 48000);
            beat_count++;
        }
        if (p.on_cross) {
            CHECK(in_bar * (uint64_t)cross % bar_frames == 0);  // At k/cross of the bar.
            cross_count++;
        }
    }
    CHECK(beat_count == 3 * beats && cross_count == 3 * cross);
}

static int energy(const int16_t *stereo, int from, int frames)
{
    long sum = 0;
    for (int i = from; i < from + frames; i++)
        sum += abs(stereo[i * 2]);
    return (int)(sum / frames);
}

static Engine g_poly;
static int16_t g_poly_out[48000 * 2 * 2];

static void testSound(void)
{
    engineInit(&g_poly);
    MetroBar bar = {.beats = 2, .subdivision = 1, .cross = 3, .accents = {METER_STRONG, METER_NORMAL}};
    EngineCommand c[] = {{.type = ENGINE_METRO_BAR, .bar = bar}, {.type = ENGINE_METRO_BPM, .id = 60},
                         {.type = ENGINE_METRO_START}};
    for (size_t i = 0; i < sizeof(c) / sizeof(c[0]); i++)
        CHECK(engineSend(&g_poly, ENGINE_FROM_APP, &c[i]));
    for (int at = 0; at < 96000; at += 480)
        engineRender(&g_poly, g_poly_out + at * 2, 480);
    // Clicks start at 0, 32000 (cross), 48000 (beat), 64000 (cross); 16000 and 80000 are grid only.
    int cross = energy(g_poly_out, 32000, 480), beat = energy(g_poly_out, 48000, 480);
    int quiet = energy(g_poly_out, 16000, 480), quiet_too = energy(g_poly_out, 80000, 480);
    CHECK(cross > 8 * quiet && beat > 8 * quiet && energy(g_poly_out, 64000, 480) > 8 * quiet_too);
}

static void testChoices(void)
{
    Config c;
    configDefaults(&c);
    c.beats = 2;
    c.subdivision = 4;
    c.cross = 0;
    char text[48];
    practiceStepSubdivision(&c, 1);  // In 4, then the polyrhythms that fit 2 beats: 3:2, 5:2, 7:2.
    CHECK(practiceCross(&c) == 3);
    practiceSubdivisionName(&c, text, sizeof(text));
    CHECK(strstr(text, "3:2") != NULL);
    practiceStepSubdivision(&c, 1);
    CHECK(practiceCross(&c) == 5);
    practiceStepSubdivision(&c, 1);
    practiceStepSubdivision(&c, 1);  // Round to Beats only.
    CHECK(practiceCross(&c) == 0 && c.subdivision == 1 && c.cross == 0);
    practiceStepSubdivision(&c, -1);
    CHECK(practiceCross(&c) == 7);
    // Three beats: 4:3 among them; a bar where it doesn't fit plays it plain.
    c.beats = 3;
    c.cross = 4;
    CHECK(practiceCross(&c) == 4);
    c.beats = 4;
    CHECK(practiceCross(&c) == 0);
    practiceSubdivisionName(&c, text, sizeof(text));
    CHECK(strstr(text, ":") == NULL);
    c.beats = 3;
    CHECK(configSave(&c, TMP_ROOT "/poly"));
    Config back;
    configLoad(&back, TMP_ROOT "/poly");
    CHECK(back.cross == 4);

    // Saved setups keep it; an older line without it has none.
    Setup s = setupFromConfig(&c);
    CHECK(s.cross == 4);
    SetupList list = {0};
    CHECK(setupsAdd(&list, s));
    CHECK(setupsSave(&list, TMP_ROOT "/poly"));
    SetupList read;
    setupsLoad(&read, TMP_ROOT "/poly");
    CHECK(read.count == 1 && read.items[0].cross == 4);
    Config applied = c;
    applied.cross = 0;
    setupApply(&read.items[0], &applied);
    CHECK(applied.cross == 4);
    FILE *f = fopen(TMP_ROOT "/poly/setups.txt", "w");
    CHECK(f != NULL);
    if (f) {
        fputs("setup=Old|90|3|4|2|311\n", f);
        fclose(f);
    }
    setupsLoad(&read, TMP_ROOT "/poly");
    CHECK(read.count == 1 && read.items[0].cross == 0 && read.items[0].subdivision == 2);
    setupSummary(&list.items[0], text, sizeof(text));
    CHECK(strstr(text, "4:3") != NULL);
}

void testPoly(void)
{
    testFits();
    checkBar(2, 3);
    checkBar(3, 4);
    checkBar(3, 2);
    checkBar(4, 5);
    testSound();
    testChoices();
}
