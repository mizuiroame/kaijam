// SPDX-License-Identifier: MIT
// The bars the metronome knows, and how loud each of their beats is. The
// tempo counts the beats written: eighths in the /8 ones.
#pragma once

#include <stddef.h>
#include <stdint.h>

#define METER_BEATS_MAX 12
#define METER_COUNT 10
#define METER_DEFAULT 3  // 4/4.

// A beat's accent.
enum {
    METER_SILENT,
    METER_NORMAL,
    METER_MEDIUM,
    METER_STRONG,
    METER_ACCENTS,
};

// A meter's beats in a bar. An index out of range is the default's.
int meterBeats(int index);
// "4/4".
const char *meterName(int index);
// The accents a meter starts with: strong on 1, medium on each group of the long ones.
void meterAccents(int index, uint8_t out[METER_BEATS_MAX]);
// The next accent a tap goes to: strong, medium, normal, silent, and strong again.
int meterNextAccent(int accent);
