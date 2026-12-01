// SPDX-License-Identifier: MIT
#include "meter.h"

#include <stdio.h>
#include <string.h>

static const int UNITS[] = {1, 2, 4, 8, 16};
#define UNIT_COUNT ((int)(sizeof(UNITS) / sizeof(UNITS[0])))
#define UNIT_QUARTER 2  // Its place in UNITS.

// Each number of beats' accents, a digit for each (METER_*).
static const char *const ACCENTS[METER_BEATS_MAX + 1] = {
    "",          "3",          "31",          "311",          "3111",          "31121",
    "311211",    "3121211",    "31112111",    "311211211",    "3112112121",    "31121121121",
    "311211211211", "3112112112121", "31121121121121", "311211211211211", "3111211121112111",
};

// In the order the metronome kept them before it had beats and unit apart (config.c reads those).
static const Meter PRESETS[METER_PRESETS] = {
    {1, 4}, {2, 4}, {3, 4}, {4, 4}, {5, 4}, {6, 4}, {6, 8}, {7, 8}, {9, 8}, {12, 8},
};

static int unitIndex(int unit)
{
    for (int i = 0; i < UNIT_COUNT; i++)
        if (UNITS[i] == unit)
            return i;
    return -1;
}

bool meterUnitValid(int unit)
{
    return unitIndex(unit) >= 0;
}

int meterStepUnit(int unit, int delta)
{
    int at = unitIndex(unit);
    at = at < 0 ? UNIT_QUARTER : at;
    return UNITS[((at + delta) % UNIT_COUNT + UNIT_COUNT) % UNIT_COUNT];
}

void meterName(Meter m, char *out, size_t size)
{
    snprintf(out, size, "%d/%d", m.beats, m.unit);
}

void meterAccents(int beats, uint8_t out[METER_BEATS_MAX])
{
    const char *digits = ACCENTS[beats < 1 || beats > METER_BEATS_MAX ? METER_BEATS_DEFAULT : beats];
    memset(out, METER_NORMAL, METER_BEATS_MAX);
    for (int i = 0; digits[i]; i++)
        out[i] = (uint8_t)(digits[i] - '0');
}

int meterNextAccent(int accent)
{
    return accent <= METER_SILENT || accent >= METER_ACCENTS ? METER_STRONG : accent - 1;
}

Meter meterPreset(int index)
{
    return index >= 0 && index < METER_PRESETS ? PRESETS[index] : (Meter){METER_BEATS_DEFAULT, METER_UNIT_DEFAULT};
}

int meterPresetOf(Meter m)
{
    for (int i = 0; i < METER_PRESETS; i++)
        if (PRESETS[i].beats == m.beats && PRESETS[i].unit == m.unit)
            return i;
    return -1;
}

Meter meterStepPreset(Meter m, int delta)
{
    int at = meterPresetOf(m);
    if (at < 0)
        return PRESETS[delta > 0 ? 0 : METER_PRESETS - 1];
    return PRESETS[((at + delta) % METER_PRESETS + METER_PRESETS) % METER_PRESETS];
}
