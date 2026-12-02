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
    int bpm;       // The tempo it was played at (the speed trainer changes it).
    int32_t bar_number;
    bool muted;    // Of a silent bar.
} BeatShown;

void beatLightReset(BeatLight *b);
void beatLightPush(BeatLight *b, const MetroPulse *pulse);
// The pulse lit when sample heard is being heard, delayed by delay samples
// (negative: lit before it's heard, for pulses not rendered yet too). False if none.
bool beatLightAt(const BeatLight *b, int64_t heard, int64_t delay, BeatShown *out);
