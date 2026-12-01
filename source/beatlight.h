// SPDX-License-Identifier: MIT
// Which beat to light: the pulses are known when they're rendered, some
// milliseconds before they're heard, so each is lit when the sound played
// reaches it, earlier or later by the delay chosen in Settings (a TV, or
// Bluetooth headphones). Pure: the app's thread only.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "metronome.h"

#define BEAT_LIGHT_KEPT 64

typedef struct {
    MetroPulse kept[BEAT_LIGHT_KEPT];  // The last pulses, a ring.
    int count, next;
} BeatLight;

typedef struct {
    int beat, sub;
    uint8_t accent;
    uint32_t age;  // Samples since it lit.
} BeatShown;

void beatLightReset(BeatLight *b);
void beatLightPush(BeatLight *b, const MetroPulse *pulse);
// The pulse lit when sample heard is being heard, delayed by delay samples
// (negative: lit before it's heard, for pulses not rendered yet too). False if none.
bool beatLightAt(const BeatLight *b, int64_t heard, int64_t delay, BeatShown *out);

// What the sound output says of itself: samples heard up to frame at tick_ns.
typedef struct {
    uint64_t frame;
    uint64_t tick_ns;
    uint32_t buffer;   // The size of its buffers: the count moves by these.
} PlayClock;

// The sample being heard at now_ns: the clock's, moved on by the time since
// (never over two buffers more: a pause isn't music).
int64_t playClockHeard(const PlayClock *clock, uint64_t now_ns);
