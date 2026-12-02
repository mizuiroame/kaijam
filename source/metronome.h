// SPDX-License-Identifier: MIT
// The metronome's timeline, in samples. Pulse n since the anchor is at
//   anchor + round(n * 60 * 48000 / (bpm * subdivision))
// worked out from n in whole numbers, never by adding up rounded intervals: at
// most half a sample off, and no drift. A new tempo takes over at the next
// pulse (the anchor moves there); a new subdivision or bar, at the next beat.
// Only the sound thread uses a running one.
//
// Practice: the speed trainer moves the tempo set by a step every so many
// bars, up (or down) to another; each bar's tempo takes over at its first
// pulse, which becomes the anchor, so it stays exact to the sample.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "meter.h"

#define METRO_RATE 48000
#define METRO_BPM_MIN 20
#define METRO_BPM_MAX 300
#define METRO_SUBDIVISION_MAX 4  // 1 beats, 2 eighths, 3 triplets, 4 sixteenths.
#define METRO_CROSS_MAX 7        // A polyrhythm's clicks across the bar, at most.

typedef struct {
    uint64_t frame;   // The sample it starts at.
    uint8_t beat;     // In the bar, from 0.
    uint8_t sub;      // In the beat: 0 is the beat itself.
    uint8_t accent;   // Accent of the beat (METER_*); a subdivision has its beat's.
    uint8_t beats, subdivision;  // The bar's and the beat's, as it was played.
    uint16_t bpm;
    int32_t bar_number;  // Since Start, from 0; a count-in's are below 0.
    bool muted;          // Of a silent bar: no click, but the light goes on.
    uint8_t cross;       // The bar's polyrhythm (its subdivision is then the grid of both): 0 is none.
    bool on_cross;       // One of the polyrhythm's clicks.
} MetroPulse;

typedef struct {
    int beats;
    int subdivision;
    int cross;  // A polyrhythm: so many even clicks across the bar against its beats; 0 is none.
    uint8_t accents[METER_BEATS_MAX];
} MetroBar;

typedef struct {
    int to;      // Speed trainer: the tempo it goes to; 0 is off.
    int step;    // Beats per minute each time,
    int every;   // every so many bars.
    int play, mute;  // Silent bars: play so many, then so many silent; mute 0 is off.
    int count_in;    // Bars before bar 0 (numbered from -count_in): 0 or 1.
} MetroPractice;

typedef struct {
    bool running;
    int bpm;              // In use; bpm_next takes over at the next pulse.
    int bpm_next;         // The one set: the trainer's start.
    MetroBar bar, bar_next;  // bar_next takes over at the next beat.
    uint64_t anchor, n;   // The next pulse is n after the anchor.
    int beat, sub;        // The next pulse's.
    MetroPractice practice, practice_next;  // practice_next takes over at the next bar.
    int32_t bar_number;   // The bar of the pulse before; bars_begun counts them.
    int32_t bars_begun;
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

// The tempo bar_number has with the trainer, from start: within what there is.
int metroTrainerBpm(int start, const MetroPractice *p, int32_t bar_number);

// True for a silent bar.
bool metroBarMuted(const MetroPractice *p, int32_t bar_number);

void metroInit(Metronome *m);
void metroSetBpm(Metronome *m, int bpm);
void metroSetBar(Metronome *m, const MetroBar *bar);
// Whether cross clicks against beats make a polyrhythm KaiJam plays: 2 to
// METRO_CROSS_MAX, beats 2 or more, and no common factor (3:2, 4:3, 5:4...).
bool metroCrossFits(int cross, int beats);
void metroSetPractice(Metronome *m, const MetroPractice *practice);
// The first pulse is at frame: a count-in's, if the practice has one.
void metroStart(Metronome *m, uint64_t frame);
// Only a count-in of bars bars: bar 0 is where it ends (the caller stops it there).
void metroStartCountIn(Metronome *m, uint64_t frame, int bars);
void metroStop(Metronome *m);
// The next pulse before sample until, if there is one; it's then gone from the timeline.
bool metroNext(Metronome *m, uint64_t until, MetroPulse *out);
