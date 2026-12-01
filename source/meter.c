// SPDX-License-Identifier: MIT
#include "meter.h"

#include <string.h>

static const struct {
    const char *name;
    uint8_t beats;
    const char *accents;  // A digit for each beat (METER_*).
} METERS[METER_COUNT] = {
    {"1/4", 1, "3"},          {"2/4", 2, "31"},     {"3/4", 3, "311"},    {"4/4", 4, "3111"},
    {"5/4", 5, "31121"},      {"6/4", 6, "311211"}, {"6/8", 6, "311211"}, {"7/8", 7, "3121211"},
    {"9/8", 9, "311211211"},  {"12/8", 12, "311211211211"},
};

static int known(int index)
{
    return index < 0 || index >= METER_COUNT ? METER_DEFAULT : index;
}

int meterBeats(int index)
{
    return METERS[known(index)].beats;
}

const char *meterName(int index)
{
    return METERS[known(index)].name;
}

void meterAccents(int index, uint8_t out[METER_BEATS_MAX])
{
    const char *digits = METERS[known(index)].accents;
    memset(out, METER_NORMAL, METER_BEATS_MAX);
    for (int i = 0; digits[i]; i++)
        out[i] = (uint8_t)(digits[i] - '0');
}

int meterNextAccent(int accent)
{
    return accent <= METER_SILENT || accent >= METER_ACCENTS ? METER_STRONG : accent - 1;
}
