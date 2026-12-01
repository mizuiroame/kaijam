// SPDX-License-Identifier: MIT
#include "tuning.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lang.h"

#define NOTE_A4 69

static const struct {
    const char *name;
    Tuning tuning;
} INSTRUMENTS[INSTRUMENT_COUNT] = {
    [INSTRUMENT_CHROMATIC] = {N_("Every note"), {0, {0}}},
    [INSTRUMENT_GUITAR] = {N_("Guitar"), {6, {40, 45, 50, 55, 59, 64}}},
    [INSTRUMENT_GUITAR_DROP_D] = {N_("Guitar, drop D"), {6, {38, 45, 50, 55, 59, 64}}},
    [INSTRUMENT_GUITAR_DADGAD] = {N_("Guitar, DADGAD"), {6, {38, 45, 50, 55, 57, 62}}},
    [INSTRUMENT_GUITAR_7] = {N_("Guitar, 7 strings"), {7, {35, 40, 45, 50, 55, 59, 64}}},
    [INSTRUMENT_BASS] = {N_("Bass"), {4, {28, 33, 38, 43}}},
    [INSTRUMENT_BASS_5] = {N_("Bass, 5 strings"), {5, {24, 28, 33, 38, 43}}},
    [INSTRUMENT_UKULELE] = {N_("Ukulele"), {4, {67, 60, 64, 69}}},
    [INSTRUMENT_VIOLIN] = {N_("Violin"), {4, {55, 62, 69, 76}}},
    [INSTRUMENT_VIOLA] = {N_("Viola"), {4, {48, 55, 62, 69}}},
    [INSTRUMENT_CELLO] = {N_("Cello"), {4, {36, 43, 50, 57}}},
    [INSTRUMENT_MANDOLIN] = {N_("Mandolin"), {4, {55, 62, 69, 76}}},
    [INSTRUMENT_BANJO] = {N_("Banjo, 5 strings"), {5, {67, 50, 55, 59, 62}}},
    [INSTRUMENT_CUSTOM] = {N_("My tuning"), {0, {0}}},
};

static bool known(int instrument)
{
    return instrument >= 0 && instrument < INSTRUMENT_COUNT;
}

const char *instrumentName(int instrument)
{
    return T(INSTRUMENTS[known(instrument) ? instrument : INSTRUMENT_CHROMATIC].name);
}

Tuning instrumentTuning(int instrument, const Tuning *custom)
{
    if (instrument == INSTRUMENT_CUSTOM)
        return *custom;
    return INSTRUMENTS[known(instrument) ? instrument : INSTRUMENT_CHROMATIC].tuning;
}

double tuningHz(int note, int a4, int calibration_tenths)
{
    return a4 * pow(2.0, (note - NOTE_A4) / 12.0 + calibration_tenths / 12000.0);
}

static double centsFrom(double hz, int note, int a4, int calibration_tenths)
{
    return 1200.0 * log2(hz / tuningHz(note, a4, calibration_tenths));
}

int tuningNearest(double hz, int a4, int calibration_tenths, double *cents)
{
    double from_a4 = hz > 0 ? centsFrom(hz, NOTE_A4, a4, calibration_tenths) : 0;
    int note = NOTE_A4 + (int)lround(from_a4 / 100.0);
    *cents = from_a4 - (note - NOTE_A4) * 100.0;
    return note;
}

int tuningNearestString(const Tuning *t, double hz, int a4, int calibration_tenths, double reach, double *cents)
{
    int best = -1;
    for (int i = 0; i < t->count && hz > 0; i++) {
        double c = centsFrom(hz, t->notes[i], a4, calibration_tenths);
        if (fabs(c) > reach)
            continue;
        best = i;
        reach = fabs(c);
        *cents = c;
    }
    return best;
}

void tuningNoteName(int note, int names, bool octave, char *out, size_t size)
{
    static const char *const LETTERS[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *const SOLFEGE[12] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};
    int pitch_class = ((note % 12) + 12) % 12, number = (note - pitch_class) / 12 - 1;
    const char *name = names == NOTES_SOLFEGE ? SOLFEGE[pitch_class] : LETTERS[pitch_class];
    if (octave)
        snprintf(out, size, "%s%d", name, number);
    else
        snprintf(out, size, "%s", name);
}

int tuningClampNote(int note)
{
    return note < TUNING_NOTE_MIN ? TUNING_NOTE_MIN : note > TUNING_NOTE_MAX ? TUNING_NOTE_MAX : note;
}

int tuningNoteOfClass(int note, int pitch_class)
{
    int best = -1;
    for (int n = TUNING_NOTE_MIN; n <= TUNING_NOTE_MAX; n++)
        if (n % 12 == pitch_class && (best < 0 || abs(n - note) < abs(best - note)))
            best = n;
    return best < 0 ? tuningClampNote(note) : best;
}
