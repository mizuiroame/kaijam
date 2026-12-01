// SPDX-License-Identifier: MIT
// Taps read every few milliseconds, apart from the screen's frames: a finger
// that comes down in the zone, or a button pressed, is a tap at once. Pure:
// the live input's thread feeds it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LIVE_FINGERS 16
#define LIVE_BUTTON_FINGER (-1)

typedef struct {
    uint32_t id;
    int x, y;  // Layout pixels.
} LiveFinger;

// Where taps count, and the buttons that tap; w 0: nowhere.
typedef struct {
    int x, y, w, h;
    uint64_t buttons;
} LiveZone;

typedef struct {
    uint32_t down[LIVE_FINGERS];  // The fingers down last time,
    int down_count;
    uint64_t held;                // and the buttons.
    int most_fingers;             // At once, since it started.
} LiveTap;

// What's down now. How many new taps there were (a chord of fingers is one each).
int liveTapUpdate(LiveTap *t, const LiveZone *zone, const LiveFinger *fingers, int count, uint64_t held);

// A zone in one number and back, to give it to another thread whole (its
// buttons go apart). Coordinates 0 to 4095.
uint64_t liveZonePack(const LiveZone *zone);
void liveZoneUnpack(uint64_t packed, LiveZone *zone);
