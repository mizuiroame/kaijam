// SPDX-License-Identifier: MIT
// The metronome's timeline, in samples. Pulse n since the anchor is at
//   anchor + round(n * 60 * 48000 / (bpm * subdivision))
// worked out from n in whole numbers, never by adding up rounded intervals: at
// most half a sample off, and no drift. A new tempo takes over at the next
// pulse (the anchor moves there); a new subdivision or bar, at the next beat.
// Only the sound thread uses a running one.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "meter.h"

#define METRO_RATE 48000
#define METRO_BPM_MIN 20
#define METRO_BPM_MAX 300
#define METRO_SUBDIVISION_MAX 4  // 1 beats, 2 eighths, 3 triplets, 4 sixteenths.

typedef struct {
    uint64_t frame;   // The sample it starts at.
    uint8_t beat;     // In the bar, from 0.
    uint8_t sub;      // In the beat: 0 is the beat itself.
    uint8_t accent;   // Accent of the beat (METER_*); a subdivision has its beat's.
    uint8_t beats, subdivision;  // The bar's and the beat's, as it was played.
    uint16_t bpm;
} MetroPulse;

typedef struct {
    int beats;
    int subdivision;
    uint8_t accents[METER_BEATS_MAX];
} MetroBar;

typedef struct {
    bool running;
    int bpm;              // In use; bpm_next takes over at the next pulse.
    int bpm_next;
    MetroBar bar, bar_next;  // bar_next takes over at the next beat.
    uint64_t anchor, n;   // The next pulse is n after the anchor.
    int beat, sub;        // The next pulse's.
} Metronome;

int metroClampBpm(int bpm);
// The Italian tempo marking a bpm is usually given ("Andante", "Allegro"), as
// printed scores and most metronomes name them. Not translated: musicians
// read them in Italian everywhere.
const char *metroTempoName(int bpm);
// The sample pulse n is at.
uint64_t metroPulseFrame(uint64_t anchor, uint64_t n, int bpm, int subdivision);
// Samples from a pulse to the next one, rounded.
uint32_t metroInterval(int bpm, int subdivision);

void metroInit(Metronome *m);
void metroSetBpm(Metronome *m, int bpm);
void metroSetBar(Metronome *m, const MetroBar *bar);
// The first pulse is at frame.
void metroStart(Metronome *m, uint64_t frame);
void metroStop(Metronome *m);
// The next pulse before sample until, if there is one; it's then gone from the timeline.
bool metroNext(Metronome *m, uint64_t until, MetroPulse *out);
