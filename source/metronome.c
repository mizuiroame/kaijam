// SPDX-License-Identifier: MIT
#include "metronome.h"

#include <string.h>

#define SAMPLES_PER_MINUTE (60ull * METRO_RATE)

static int clampInt(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int metroClampBpm(int bpm)
{
    return clampInt(bpm, METRO_BPM_MIN, METRO_BPM_MAX);
}

const char *metroTempoName(int bpm)
{
    static const struct {
        int below;  // From the row before up to this bpm, not included.
        const char *name;
    } NAMES[] = {{40, "Grave"},     {60, "Largo"},  {66, "Larghetto"}, {76, "Adagio"}, {108, "Andante"},
                 {120, "Moderato"}, {168, "Allegro"}, {177, "Vivace"}, {200, "Presto"}};
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++)
        if (bpm < NAMES[i].below)
            return NAMES[i].name;
    return "Prestissimo";
}

uint64_t metroPulseFrame(uint64_t anchor, uint64_t n, int bpm, int subdivision)
{
    uint64_t per_minute = (uint64_t)bpm * (uint64_t)subdivision;
    return anchor + (n * SAMPLES_PER_MINUTE + per_minute / 2) / per_minute;
}

uint32_t metroInterval(int bpm, int subdivision)
{
    return (uint32_t)metroPulseFrame(0, 1, bpm, subdivision);
}

int metroTrainerBpm(int start, const MetroPractice *p, int32_t bar_number)
{
    start = metroClampBpm(start);
    if (p->to <= 0 || bar_number <= 0)
        return start;
    int to = metroClampBpm(p->to), step = p->step > 0 ? p->step : 1, every = p->every > 0 ? p->every : 1;
    int64_t moved = (int64_t)(bar_number / every) * step;
    if (to >= start)
        return moved >= to - start ? to : start + (int)moved;
    return moved >= start - to ? to : start - (int)moved;
}

bool metroBarMuted(const MetroPractice *p, int32_t bar_number)
{
    if (p->mute <= 0 || bar_number < 0)
        return false;
    int play = p->play > 0 ? p->play : 1;
    return bar_number % (play + p->mute) >= play;
}

void metroInit(Metronome *m)
{
    memset(m, 0, sizeof(*m));
    m->bpm = m->bpm_next = 120;
    m->bar = (MetroBar){.beats = METER_BEATS_DEFAULT, .subdivision = 1};
    meterAccents(METER_BEATS_DEFAULT, m->bar.accents);
    m->bar_next = m->bar;
}

void metroSetBpm(Metronome *m, int bpm)
{
    m->bpm_next = metroClampBpm(bpm);
}

static int commonFactor(int a, int b)
{
    while (b) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

bool metroCrossFits(int cross, int beats)
{
    return cross >= 2 && cross <= METRO_CROSS_MAX && beats >= 2 && beats <= METER_BEATS_MAX &&
           commonFactor(cross, beats) == 1;
}

void metroSetBar(Metronome *m, const MetroBar *bar)
{
    m->bar_next = *bar;
    m->bar_next.beats = clampInt(bar->beats, 1, METER_BEATS_MAX);
    m->bar_next.subdivision = clampInt(bar->subdivision, 1, METRO_SUBDIVISION_MAX);
    // A polyrhythm's grid: with no common factor, cross pulses a beat.
    m->bar_next.cross = metroCrossFits(bar->cross, m->bar_next.beats) ? bar->cross : 0;
    if (m->bar_next.cross)
        m->bar_next.subdivision = m->bar_next.cross;
}

void metroSetPractice(Metronome *m, const MetroPractice *practice)
{
    m->practice_next = *practice;
}

void metroStart(Metronome *m, uint64_t frame)
{
    m->running = true;
    m->bpm = m->bpm_next;
    m->bar = m->bar_next;
    m->practice = m->practice_next;
    m->bars_begun = m->practice.count_in > 0 ? -m->practice.count_in : 0;
    m->anchor = frame;
    m->n = 0;
    m->beat = m->sub = 0;
}

void metroStartCountIn(Metronome *m, uint64_t frame, int bars)
{
    metroStart(m, frame);
    m->bars_begun = -bars;
}

void metroStop(Metronome *m)
{
    m->running = false;
}

// What was asked for takes over at the pulse at frame, which becomes the anchor.
static void takeChanges(Metronome *m, uint64_t frame)
{
    int bpm = m->bpm, subdivision = m->bar.subdivision;
    if (m->sub == 0) {
        m->bar = m->bar_next;
        if (m->beat >= m->bar.beats)
            m->beat = 0;
        if (m->beat == 0) {
            m->bar_number = m->bars_begun++;
            m->practice = m->practice_next;
        }
    }
    m->bpm = metroTrainerBpm(m->bpm_next, &m->practice, m->bar_number);
    if (m->bpm != bpm || m->bar.subdivision != subdivision) {
        m->anchor = frame;
        m->n = 0;
    }
}

bool metroNext(Metronome *m, uint64_t until, MetroPulse *out)
{
    if (!m->running)
        return false;
    uint64_t frame = metroPulseFrame(m->anchor, m->n, m->bpm, m->bar.subdivision);
    if (frame >= until)
        return false;
    takeChanges(m, frame);
    *out = (MetroPulse){.frame = frame, .beat = (uint8_t)m->beat, .sub = (uint8_t)m->sub,
                        .accent = m->bar.accents[m->beat], .beats = (uint8_t)m->bar.beats,
                        .subdivision = (uint8_t)m->bar.subdivision, .bpm = (uint16_t)m->bpm,
                        .bar_number = m->bar_number, .muted = metroBarMuted(&m->practice, m->bar_number),
                        .cross = (uint8_t)m->bar.cross,
                        // The k-th pulse of beats * cross in the bar is a cross click when k is a multiple of beats.
                        .on_cross = m->bar.cross && (m->beat * m->bar.subdivision + m->sub) % m->bar.beats == 0};
    m->n++;
    if (++m->sub >= m->bar.subdivision) {
        m->sub = 0;
        m->beat = (m->beat + 1) % m->bar.beats;
    }
    return true;
}
