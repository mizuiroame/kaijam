// Practice on the metronome's timeline: the speed trainer (the tempo climbs
// by steps at the start of a bar), over hours, as the clicks' own hours.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "config.h"
#include "engine.h"
#include "metronome.h"
#include "noteglyph.h"
#include "practice.h"
#include "taptempo.h"
#include "settings.h"

#define SPM (60ull * METRO_RATE)
#define HOUR_FRAMES (3600ull * METRO_RATE)

static void testTrainerBpm(void)
{
    MetroPractice p = {.to = 100, .step = 5, .every = 2};
    CHECK(metroTrainerBpm(80, &p, 0) == 80 && metroTrainerBpm(80, &p, 1) == 80);
    CHECK(metroTrainerBpm(80, &p, 2) == 85 && metroTrainerBpm(80, &p, 7) == 95);
    CHECK(metroTrainerBpm(80, &p, 8) == 100 && metroTrainerBpm(80, &p, 9999999) == 100);  // Stays at the end.
    p.to = 60;  // Below the start: it slows down.
    CHECK(metroTrainerBpm(80, &p, 2) == 75 && metroTrainerBpm(80, &p, 100) == 60);
    p.to = 0;  // Off.
    CHECK(metroTrainerBpm(80, &p, 100) == 80);
    p = (MetroPractice){.to = 300, .step = 0, .every = 0};  // Nonsense: still within what there is.
    CHECK(metroTrainerBpm(80, &p, 100) >= METRO_BPM_MIN && metroTrainerBpm(80, &p, 100) <= METRO_BPM_MAX);
    p = (MetroPractice){.to = 9999, .step = 50, .every = 1};
    CHECK(metroTrainerBpm(80, &p, 1000) == METRO_BPM_MAX);
    CHECK(metroTrainerBpm(80, &p, -1) == 80);  // Before bar 1 (a count-in): the start.
}

// What the timeline should be, worked out apart: the tempo of each bar from
// the trainer, the anchor moved to the pulse where the tempo changes.
typedef struct {
    uint64_t anchor, n;
    int bpm;
} Model;

static uint64_t modelNext(Model *mo, int bpm, int sub)
{
    if (bpm != mo->bpm) {
        mo->anchor = metroPulseFrame(mo->anchor, mo->n, mo->bpm, sub);
        mo->n = 0;
        mo->bpm = bpm;
    }
    return metroPulseFrame(mo->anchor, mo->n++, bpm, sub);
}

// An hour with the trainer on, in buffers of size (0: random). Pulses off the
// model, out of order, with the wrong bar or beat, or whose interval is over a
// sample from its tempo's.
static long trainerHourErrors(int start_bpm, MetroPractice practice, int beats, int sub, int size)
{
    int count_in = practice.count_in;
    Metronome m;
    metroInit(&m);
    MetroBar bar = {.beats = beats, .subdivision = sub, .accents = {3}};
    metroSetBar(&m, &bar);
    metroSetBpm(&m, start_bpm);
    metroSetPractice(&m, &practice);
    uint64_t t0 = (uint64_t)(rand() % 100000);
    metroStart(&m, t0);
    Model mo = {.anchor = t0, .bpm = start_bpm};
    long errors = 0, n = 0;
    uint64_t last = 0;
    int last_bpm = start_bpm;
    for (uint64_t at = t0; at < t0 + HOUR_FRAMES;) {
        uint64_t until = at + (uint64_t)(size ? size : 1 + rand() % 2000);
        MetroPulse p;
        while (metroNext(&m, until, &p)) {
            long bar_number = n / (beats * sub) - count_in;
            int bpm = metroTrainerBpm(start_bpm, &practice, bar_number);
            uint64_t want = modelNext(&mo, bpm, sub);
            // From the pulse before, at that one's tempo: less than a sample from the exact interval.
            int64_t den = (int64_t)last_bpm * sub;
            bool interval_ok = n == 0 || llabs((int64_t)(p.frame - last) * den - (int64_t)SPM) < den;
            bool muted = metroBarMuted(&practice, (int32_t)bar_number);
            if (p.frame != want || p.frame < at || p.frame >= until || p.bpm != bpm || p.bar_number != bar_number ||
                p.muted != muted || (bar_number < 0 && p.muted) ||
                p.beat != n / sub % beats || p.sub != n % sub || !interval_ok)
                errors++;
            last = p.frame;
            last_bpm = bpm;
            n++;
        }
        at = until;
    }
    return errors;
}

static void testTrainerHours(void)
{
    static const int SIZES[] = {480, 512, 1024, 0};
    long errors = 0;
    int runs = 0;
    for (int i = 0; i < 48; i++, runs++) {
        int start = METRO_BPM_MIN + rand() % (METRO_BPM_MAX - METRO_BPM_MIN + 1);
        MetroPractice p = {.to = METRO_BPM_MIN + rand() % (METRO_BPM_MAX - METRO_BPM_MIN + 1),
                           .step = 1 + rand() % 10, .every = 1 + rand() % 8, .play = 1 + rand() % 4,
                           .mute = rand() % 3, .count_in = i % 2};
        errors += trainerHourErrors(start, p, 1 + rand() % METER_BEATS_MAX, 1 + i % METRO_SUBDIVISION_MAX, SIZES[i % 4]);
    }
    // The longest climb there is: one bpm every bar of one beat, from 20 to 300, and back down.
    errors += trainerHourErrors(METRO_BPM_MIN, (MetroPractice){.to = METRO_BPM_MAX, .step = 1, .every = 1}, 1, 4, 0);
    errors += trainerHourErrors(METRO_BPM_MAX, (MetroPractice){.to = METRO_BPM_MIN, .step = 1, .every = 1}, 1, 3, 0);
    runs += 2;
    printf("speed trainer: %d hours simulated (random tempos, steps, bars, buffers, silent bars, count-ins), "
           "%ld pulses wrong\n", runs, errors);
    CHECK(errors == 0);
}

// Turned on, changed or off while it plays: from the next bar.
static void testTrainerChanges(void)
{
    Metronome m;
    MetroPulse p;
    metroInit(&m);
    MetroBar bar = {.beats = 2, .subdivision = 1, .accents = {3, 1}};
    metroSetBar(&m, &bar);
    metroSetBpm(&m, 60);
    metroStart(&m, 0);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 0 && p.bar_number == 0 && p.bpm == 60);
    MetroPractice practice = {.to = 120, .step = 60, .every = 1};
    metroSetPractice(&m, &practice);  // In bar 0: its second beat is still at 60.
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 48000 && p.bpm == 60 && p.bar_number == 0);
    // Bar 1 is one step up from the start (60 + 60), at the bar's first beat.
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 96000 && p.bpm == 120 && p.bar_number == 1 && p.beat == 0);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 120000 && p.bpm == 120);
    metroSetBpm(&m, 70);  // The start changed: now 70 + 60, capped at 120, from the next pulse.
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 144000 && p.bpm == 120 && p.bar_number == 2);
    practice.to = 0;  // Off: from the next bar, the tempo set.
    metroSetPractice(&m, &practice);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.bpm == 120 && p.bar_number == 2 && p.beat == 1);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.bpm == 70 && p.bar_number == 3 && p.frame == 192000);
    // Fewer beats than the one it's on: a new bar starts there, and counts.
    bar.beats = 8;
    metroSetBar(&m, &bar);
    for (int i = 0; i < 5; i++)
        CHECK(metroNext(&m, UINT64_MAX, &p));
    CHECK(p.beat == 5 && p.bar_number == 3);
    bar.beats = 3;
    metroSetBar(&m, &bar);
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.beat == 0 && p.bar_number == 4);
    metroStart(&m, 0);  // Start again: bar 0.
    CHECK(metroNext(&m, UINT64_MAX, &p) && p.bar_number == 0 && p.frame == 0);
}

// The Metronome tab's Practice control and the Settings page's rows, on the settings kept.
static void testPracticeSettings(void)
{
    Config c;
    configDefaults(&c);
    CHECK(practiceMode(&c) == PRACTICE_OFF && practiceOf(&c).to == 0);
    practiceStepMode(&c, 1);
    CHECK(practiceMode(&c) == PRACTICE_TRAINER && c.trainer_on);
    MetroPractice p = practiceOf(&c);
    CHECK(p.to == c.trainer_to && p.step == c.trainer_step && p.every == c.trainer_every && p.to > 0);
    practiceStepMode(&c, -1);
    CHECK(practiceMode(&c) == PRACTICE_OFF && !c.trainer_on && practiceOf(&c).to == 0);
    practiceStepMode(&c, -1);  // Around.
    CHECK(practiceMode(&c) == PRACTICE_BOTH && c.trainer_on && c.mute_on);
    practiceStepMode(&c, -1);
    CHECK(practiceMode(&c) == PRACTICE_MUTED && !c.trainer_on && c.mute_on);
    p = practiceOf(&c);
    CHECK(p.to == 0 && p.play == c.mute_play && p.mute == c.mute_bars && p.mute > 0);
    for (int i = 0; i < 100; i++) {
        practiceChange(&c, SETTING_MUTE_PLAY, -1);
        practiceChange(&c, SETTING_MUTE_SILENT, -1);
    }
    CHECK(c.mute_play == 1 && c.mute_bars == 1);
    for (int i = 0; i < 100; i++) {
        practiceChange(&c, SETTING_MUTE_PLAY, 1);
        practiceChange(&c, SETTING_MUTE_SILENT, 1);
    }
    CHECK(c.mute_play == PRACTICE_BARS_MAX && c.mute_bars == PRACTICE_BARS_MAX);
    practiceChange(&c, SETTING_MUTE, 1);
    CHECK(!c.mute_on && practiceOf(&c).mute == 0);
    configDefaults(&c);
    int to = c.trainer_to;
    practiceChange(&c, SETTING_TRAINER_TO, 1);
    CHECK(c.trainer_to == to + PRACTICE_TO_STEP);
    for (int i = 0; i < 200; i++)
        practiceChange(&c, SETTING_TRAINER_TO, 1);
    CHECK(c.trainer_to == METRO_BPM_MAX);
    for (int i = 0; i < 200; i++) {
        practiceChange(&c, SETTING_TRAINER_STEP, -1);
        practiceChange(&c, SETTING_TRAINER_EVERY, -1);
        practiceChange(&c, SETTING_TRAINER_TO, -1);
    }
    CHECK(c.trainer_to == METRO_BPM_MIN && c.trainer_step == 1 && c.trainer_every == 1);
    for (int i = 0; i < 200; i++) {
        practiceChange(&c, SETTING_TRAINER_STEP, 1);
        practiceChange(&c, SETTING_TRAINER_EVERY, 1);
    }
    CHECK(c.trainer_step == PRACTICE_STEP_MAX && c.trainer_every == PRACTICE_EVERY_MAX);
    practiceChange(&c, SETTING_TRAINER, 1);
    CHECK(c.trainer_on && practiceMode(&c) == PRACTICE_TRAINER);
    practiceChange(&c, SETTING_TRAINER, -1);
    CHECK(!c.trainer_on);
    // Kept on the card.
    c.trainer_on = 1;
    c.trainer_to = 185;
    c.trainer_step = 3;
    c.trainer_every = 6;
    CHECK(configSave(&c, TMP_ROOT "/practice"));
    Config back;
    configLoad(&back, TMP_ROOT "/practice");
    CHECK(back.trainer_on == 1 && back.trainer_to == 185 && back.trainer_step == 3 && back.trainer_every == 6);
    CHECK(back.mute_on == c.mute_on && back.mute_play == c.mute_play && back.mute_bars == c.mute_bars);
    char text[64];
    practiceValue(&c, SETTING_TRAINER_TO, text, sizeof(text));
    CHECK(strcmp(text, "\xEE\x80\x82" " = 185") == 0);  // The note is drawn: noteglyph.h.
    practiceValue(&c, SETTING_TRAINER_STEP, text, sizeof(text));
    CHECK(strcmp(text, "+3 bpm") == 0);
    practiceValue(&c, SETTING_CLICK_SOUND, text, sizeof(text));  // Not one of its rows.
    CHECK(!text[0]);
    CHECK(practiceOf(&c).count_in == 0);
    practiceChange(&c, SETTING_COUNT_IN, 1);
    CHECK(c.count_in == 1 && practiceOf(&c).count_in == 1);
    practiceValue(&c, SETTING_COUNT_IN, text, sizeof(text));
    CHECK(text[0]);
    CHECK(configSave(&c, TMP_ROOT "/practice"));
    configLoad(&back, TMP_ROOT "/practice");
    CHECK(back.count_in == 1);
    CHECK(practiceModeName(PRACTICE_TRAINER)[0] && practiceModeName(PRACTICE_OFF)[0] && !practiceModeName(99)[0]);
}

static void testMutedBars(void)
{
    MetroPractice p = {.play = 3, .mute = 2};
    bool want[] = {false, false, false, true, true, false, false, false, true, true};
    bool right = true;
    for (int bar = 0; bar < 10; bar++)
        right = right && metroBarMuted(&p, bar) == want[bar];
    CHECK(right);
    CHECK(!metroBarMuted(&p, -1));  // A count-in sounds.
    p.mute = 0;  // Off.
    CHECK(!metroBarMuted(&p, 3) && !metroBarMuted(&p, 4));
    p = (MetroPractice){.play = 0, .mute = 1};  // Nonsense: at least one bar played.
    CHECK(!metroBarMuted(&p, 0) && metroBarMuted(&p, 1) && !metroBarMuted(&p, 2));
    // On the timeline: every pulse of a silent bar says so, and the time goes on as ever.
    Metronome m;
    metroInit(&m);
    MetroBar bar = {.beats = 3, .subdivision = 2, .accents = {3, 1, 1}};
    metroSetBar(&m, &bar);
    metroSetBpm(&m, 90);
    p = (MetroPractice){.play = 1, .mute = 1};
    metroSetPractice(&m, &p);
    metroStart(&m, 500);
    MetroPulse pulse;
    long wrong = 0;
    for (uint64_t n = 0; n < 6000; n++) {
        if (!metroNext(&m, UINT64_MAX, &pulse))
            wrong++;
        bool silent = (n / 6) % 2 == 1;
        if (pulse.muted != silent || pulse.frame != metroPulseFrame(500, n, 90, 2))
            wrong++;
    }
    CHECK(wrong == 0);
}

// The engine: a silent bar makes no sound, and its pulses still reach the light.
static void testMutedSound(void)
{
    static Engine e;
    static int16_t out[48000 * 2 * 4];
    engineInit(&e);
    EngineCommand c = {.type = ENGINE_METRO_BAR, .bar = {.beats = 2, .subdivision = 1, .accents = {3, 1}}};
    CHECK(engineSend(&e, ENGINE_FROM_APP, &c));
    c = (EngineCommand){.type = ENGINE_METRO_BPM, .id = 120};  // A bar a second.
    CHECK(engineSend(&e, ENGINE_FROM_APP, &c));
    c = (EngineCommand){.type = ENGINE_METRO_PRACTICE, .practice = {.play = 1, .mute = 1}};
    CHECK(engineSend(&e, ENGINE_FROM_APP, &c));
    c = (EngineCommand){.type = ENGINE_METRO_START};
    CHECK(engineSend(&e, ENGINE_FROM_APP, &c));
    for (int at = 0; at < 48000 * 4; at += 480)
        engineRender(&e, out + at * 2, 480);
    int loud[8] = {0};  // By half seconds: a beat each. A click dies out in less.
    for (int i = 0; i < 48000 * 4; i++) {
        int v = abs(out[i * 2]), half = i / 24000;
        loud[half] = v > loud[half] ? v : loud[half];
    }
    CHECK(loud[0] > 10000 && loud[1] > 1000 && loud[3] == 0 && loud[4] > 10000 && loud[7] == 0);
    MetroPulse p;
    int pulses = 0, muted = 0;
    while (engineNextPulse(&e, &p)) {
        pulses++;
        muted += p.muted;
    }
    CHECK(pulses == 8 && muted == 4);
}

// The engine's count-in for Tones: a bar of clicks, then the tone from the
// next bar's first sample, and the metronome stops; cancelled, nothing comes.
static Engine g_count;
static int16_t g_count_out[48000 * 2 * 4];

static void countSend(EngineCommand c)
{
    CHECK(engineSend(&g_count, ENGINE_FROM_APP, &c));
}

static void countRender(int frames)
{
    for (int at = 0; at < frames; at += 480)
        engineRender(&g_count, g_count_out + at * 2, 480);
}

static void testToneCountIn(void)
{
    engineInit(&g_count);
    countSend((EngineCommand){.type = ENGINE_METRO_BAR, .bar = {.beats = 4, .subdivision = 1, .accents = {3, 1, 1, 1}}});
    countSend((EngineCommand){.type = ENGINE_METRO_BPM, .id = 240});  // A bar a second.
    countSend((EngineCommand){.type = ENGINE_TONE_COUNT_IN, .id = 1, .kind = WAVE_SINE, .value = 440.0f});
    countRender(4800);
    CHECK(atomic_load(&g_count.counting_in) && atomic_load(&g_count.metro_running));
    countSend((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = WAVE_SINE, .value = 220.0f});  // Retuned meanwhile.
    countRender(48000 * 2 - 4800);
    // Clicks at 0, 0.25, 0.5 and 0.75 s; no tone before 1 s; from 1 s a 220 Hz tone and no fifth click.
    int crossings = 0;
    for (int i = 48000 + 4800; i < 48000 * 2; i++)
        crossings += (g_count_out[i * 2 - 2] < 0) != (g_count_out[i * 2] < 0);
    CHECK(g_count_out[0] != 0);  // The count-in's first click.
    CHECK(crossings > 2 * 220 * 0.9 * 0.85 && crossings < 2 * 220 * 0.9 * 1.15);
    CHECK(!atomic_load(&g_count.counting_in) && !atomic_load(&g_count.metro_running) && atomic_load(&g_count.voices_on) == 1);
    MetroPulse p;
    int pulses = 0;
    while (engineNextPulse(&g_count, &p))
        pulses += p.bar_number < 0;
    CHECK(pulses == 4);

    // Stopped during the count-in: no tone after it.
    engineInit(&g_count);
    countSend((EngineCommand){.type = ENGINE_METRO_BPM, .id = 240});
    countSend((EngineCommand){.type = ENGINE_TONE_COUNT_IN, .id = 1, .kind = WAVE_SINE, .value = 440.0f});
    countRender(24000);
    countSend((EngineCommand){.type = ENGINE_TONE_OFF, .id = 1});
    countRender(48000 * 2);
    int loud = 0;
    for (int i = 48000; i < 48000 * 2; i++)
        loud = abs(g_count_out[i * 2]) > loud ? abs(g_count_out[i * 2]) : loud;
    CHECK(loud == 0 && !atomic_load(&g_count.metro_running) && !atomic_load(&g_count.counting_in));

    // The metronome started during the count-in: the tone comes now, and the metronome goes on.
    engineInit(&g_count);
    countSend((EngineCommand){.type = ENGINE_METRO_BPM, .id = 240});
    countSend((EngineCommand){.type = ENGINE_TONE_COUNT_IN, .id = 1, .kind = WAVE_SINE, .value = 440.0f});
    countRender(4800);
    countSend((EngineCommand){.type = ENGINE_METRO_START});
    countRender(48000 * 2);
    CHECK(atomic_load(&g_count.metro_running) && !atomic_load(&g_count.counting_in));
    CHECK(atomic_load(&g_count.voices_on) >= 1);

    // With the metronome already playing, the tone doesn't wait.
    countSend((EngineCommand){.type = ENGINE_TONE_OFF, .id = 1});
    countRender(48000);
    countSend((EngineCommand){.type = ENGINE_TONE_COUNT_IN, .id = 2, .kind = WAVE_SINE, .value = 440.0f});
    countRender(480);
    CHECK(!atomic_load(&g_count.counting_in) && atomic_load(&g_count.metro_running));
}

// The metronome's count-in: a bar numbered -1 before bar 0, never silent, at the tempo set.
static void testMetronomeCountIn(void)
{
    Metronome m;
    metroInit(&m);
    MetroBar bar = {.beats = 3, .subdivision = 1, .accents = {3, 1, 1}};
    metroSetBar(&m, &bar);
    metroSetBpm(&m, 60);
    MetroPractice p = {.to = 120, .step = 10, .every = 1, .play = 1, .mute = 1, .count_in = 1};
    metroSetPractice(&m, &p);
    metroStart(&m, 0);
    MetroPulse pulse;
    for (int i = 0; i < 3; i++)
        CHECK(metroNext(&m, UINT64_MAX, &pulse) && pulse.bar_number == -1 && !pulse.muted && pulse.bpm == 60 &&
              pulse.frame == (uint64_t)i * 48000);
    CHECK(metroNext(&m, UINT64_MAX, &pulse) && pulse.bar_number == 0 && pulse.bpm == 60 && pulse.frame == 144000);
    for (int i = 0; i < 3; i++)
        CHECK(metroNext(&m, UINT64_MAX, &pulse));
    CHECK(pulse.bar_number == 1 && pulse.bpm == 70 && pulse.muted);
}

// 6/8 at 120 eighths a minute, or at 40 dotted quarters: the same clicks to the
// sample (one each 24000), accented on the 1st and 4th eighths.
static void testCompoundSchedule(void)
{
    Config c;
    configDefaults(&c);
    c.beats = 6, c.beat_unit = 8, c.subdivision = 1, c.bpm = 120;
    CHECK(practiceCompound(&c) && !practiceDotted(&c) && practicePulses(&c) == 6);
    for (int dotted = 0; dotted < 2; dotted++) {
        if (dotted)
            CHECK(practiceToggleDotted(&c) && c.dotted && c.bpm == 40 && c.subdivision == 1);
        if (dotted)
            practiceStepSubdivision(&c, 1);  // Beats only, then the eighths.
        CHECK(practiceSubdivision(&c) == (dotted ? 3 : 1) && practicePulses(&c) == (dotted ? 2 : 6));
        Metronome m;
        metroInit(&m);
        MetroBar bar = practiceBar(&c);
        metroSetBar(&m, &bar);
        metroSetBpm(&m, c.bpm);
        metroStart(&m, 1000);
        for (int n = 0; n < 6 * 40; n++) {  // 40 bars.
            MetroPulse p;
            CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == 1000 + (uint64_t)n * 24000);
            int eighth = dotted ? p.beat * 3 + p.sub : p.beat;
            CHECK(eighth == n % 6 && p.accent == c.accents[6][dotted ? p.beat * 3 : eighth]);
            CHECK(!dotted || p.sub != 0 || (p.accent == METER_STRONG) == (n % 6 == 0));  // An eighth has its pulse's accent.
        }
    }
    CHECK(c.accents[6][0] == METER_STRONG && c.accents[6][3] > c.accents[6][1]);  // The pulses are the accented ones.
    char text[32];
    practiceTempoText(&c, c.bpm, text, sizeof(text));
    CHECK(strcmp(text, "\xEE\x80\x87" " = 40") == 0);
    CHECK(practiceToggleDotted(&c) && !c.dotted && c.bpm == 120);  // Back: the same music.
    c.beats = 7;
    CHECK(!practiceCompound(&c) && !practiceToggleDotted(&c));
    c.beats = 12, c.beat_unit = 4, c.dotted = 1;  // 12/4 isn't compound: dotted has no say.
    CHECK(!practiceDotted(&c) && practicePulses(&c) == 12);
}

// Dotted, the taps are the pulses: one a second is 60 dotted quarters, and the
// bar's six eighths fall a third of a second apart.
static void testDottedTaps(void)
{
    Config c;
    configDefaults(&c);
    c.beats = 6, c.beat_unit = 8, c.subdivision = 3, c.bpm = 180;
    CHECK(practiceToggleDotted(&c) && c.bpm == 60 && practiceSubdivision(&c) == 3);
    TapTempo t;
    tapReset(&t);
    int bpm = 0;
    for (int i = 0; i < 4; i++)
        bpm = tapAdd(&t, 2000000000ull + (uint64_t)i * 1000000000ull);
    CHECK(bpm == 60);
    c.bpm = bpm;
    Metronome m;
    metroInit(&m);
    MetroBar bar = practiceBar(&c);
    metroSetBar(&m, &bar);
    metroSetBpm(&m, c.bpm);
    metroStart(&m, 0);
    for (int n = 0; n < 12; n++) {
        MetroPulse p;
        CHECK(metroNext(&m, UINT64_MAX, &p) && p.frame == (uint64_t)n * 16000 && p.beat == n / 3 % 2 && p.sub == n % 3);
    }
    // The speed trainer counts the same note: up to 90 dotted quarters.
    c.trainer_to = 270;
    c.dotted = 0, c.bpm = 180;
    CHECK(practiceToggleDotted(&c) && c.trainer_to == 90);
    c.trainer_on = 1;
    CHECK(practiceOf(&c).to == 90);
    char text[64];
    practiceValue(&c, SETTING_TRAINER_TO, text, sizeof(text));
    CHECK(strcmp(text, "\xEE\x80\x87" " = 90") == 0);
    practiceSubdivisionName(&c, text, sizeof(text));
    CHECK(strcmp(text, "In 3 (the eighths)") == 0);
}

// The notes drawn next to the tempo: each has ink, a dot makes it wider, and
// what isn't one is left to the fonts.
static void testNoteGlyphs(void)
{
    NoteGlyph g;
    CHECK(!noteGlyphMake('A', 30, &g) && !noteGlyphMake(NOTE_GLYPH_FIRST + NOTE_GLYPH_COUNT, 30, &g));
    CHECK(!noteGlyphMake(NOTE_GLYPH_FIRST, 0, &g));
    for (int i = 0; i < NOTE_GLYPH_COUNT; i++) {
        float plain = 0.0f;
        if (i >= NOTE_GLYPH_DOTTED) {
            CHECK(noteGlyphMake(NOTE_GLYPH_FIRST + (uint32_t)(i - NOTE_GLYPH_DOTTED), 30, &g));
            plain = g.advance;
            free(g.bitmap);
        }
        CHECK(noteGlyphMake(NOTE_GLYPH_FIRST + (uint32_t)i, 30, &g) && g.bitmap && g.w > 0 && g.h > 20);
        long ink = 0;
        for (int k = 0; k < g.w * g.h; k++)
            ink += g.bitmap[k];
        CHECK(ink > 255 * 20 && g.advance > plain && g.yoff < 0);
        free(g.bitmap);
    }
    char text[4];
    noteGlyphText(4, false, text);
    CHECK(strcmp(text, "\xEE\x80\x82") == 0);
    noteGlyphText(16, true, text);
    CHECK(strcmp(text, "\xEE\x80\x89") == 0);
    noteGlyphText(3, false, text);  // Not a note: a quarter.
    CHECK(strcmp(text, "\xEE\x80\x82") == 0);
}

void testPractice(void)
{
    testNoteGlyphs();
    testCompoundSchedule();
    testDottedTaps();
    testMetronomeCountIn();
    testToneCountIn();
    testMutedSound();
    testMutedBars();
    testPracticeSettings();
    testTrainerBpm();
    testTrainerChanges();
    testTrainerHours();
}
