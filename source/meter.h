// SPDX-License-Identifier: MIT
// The metronome's bars: how many beats (1 to 16), which note each one is (1,
// 2, 4, 8 or 16), and how loud each beat is. The tempo counts the beats
// written: at 120, 6/8 has 120 eighths a minute, and 3/4, 120 quarters.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define METER_BEATS_MAX 16
#define METER_BEATS_DEFAULT 4
#define METER_UNIT_DEFAULT 4

// A beat's accent.
enum {
    METER_SILENT,
    METER_NORMAL,
    METER_MEDIUM,
    METER_STRONG,
    METER_ACCENTS,
};

typedef struct {
    int beats, unit;
} Meter;

// The unit delta steps away (1, 2, 4, 8, 16, and around). One that isn't one counts as 4.
int meterStepUnit(int unit, int delta);
bool meterUnitValid(int unit);
// "4/4".
void meterName(Meter m, char *out, size_t size);
// The accents a number of beats starts with: strong on 1, medium on each group.
void meterAccents(int beats, uint8_t out[METER_BEATS_MAX]);
// The next accent a tap goes to: strong, medium, normal, silent, and strong again.
int meterNextAccent(int accent);

// The usual bars, and the one a meter is (-1 if none).
#define METER_PRESETS 10
Meter meterPreset(int index);
int meterPresetOf(Meter m);
// From a meter, the usual bar delta steps on; from any other, the first or the last one.
Meter meterStepPreset(Meter m, int delta);
