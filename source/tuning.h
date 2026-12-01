// SPDX-License-Identifier: MIT
// Notes, their frequencies, and the instruments' strings. Notes are MIDI
// numbers (A4 is 69); A4 and the calibration come from Settings.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#define TUNING_A4_MIN 415
#define TUNING_A4_MAX 466
#define TUNING_NOTE_MIN 24   // C1,
#define TUNING_NOTE_MAX 108  // to C8.
#define TUNING_STRINGS_MAX 8
#define TUNING_STRINGS_MIN 1
#define TUNING_CUSTOM_MIN 4  // Strings of one's own tuning, at least.
#define TUNING_CALIBRATION_MAX 100  // Tenths of a cent.

typedef enum {
    INSTRUMENT_CHROMATIC,  // Every note, no strings.
    INSTRUMENT_GUITAR,
    INSTRUMENT_GUITAR_DROP_D,
    INSTRUMENT_GUITAR_DADGAD,
    INSTRUMENT_GUITAR_7,
    INSTRUMENT_BASS,
    INSTRUMENT_BASS_5,
    INSTRUMENT_UKULELE,
    INSTRUMENT_VIOLIN,
    INSTRUMENT_VIOLA,
    INSTRUMENT_CELLO,
    INSTRUMENT_MANDOLIN,
    INSTRUMENT_BANJO,
    INSTRUMENT_CUSTOM,     // One's own.
    INSTRUMENT_COUNT,
} Instrument;

typedef struct {
    int count;
    int notes[TUNING_STRINGS_MAX];  // From the lowest-numbered string's... as they're shown, left to right.
} Tuning;

typedef enum {
    NOTES_LETTERS,  // C D E
    NOTES_SOLFEGE,  // Do Re Mi
    NOTES_COUNT,
} NoteNames;

// The name to show (translated).
const char *instrumentName(int instrument);
// An instrument's strings: custom's for INSTRUMENT_CUSTOM, none for the chromatic one.
Tuning instrumentTuning(int instrument, const Tuning *custom);

// Cents are added to every frequency (the calibration, in tenths).
double tuningHz(int note, int a4, int calibration_tenths);
// The nearest note to hz, and how far it is in cents (-50 to 50).
int tuningNearest(double hz, int a4, int calibration_tenths, double *cents);
// The string nearest to hz, within reach cents; -1 if none is.
int tuningNearestString(const Tuning *t, double hz, int a4, int calibration_tenths, double reach, double *cents);

// "C#4" or "Do#4"; without the octave if !octave.
void tuningNoteName(int note, int names, bool octave, char *out, size_t size);
int tuningClampNote(int note);
// The note of a pitch class (0 C to 11 B) nearest to note, within the range.
int tuningNoteOfClass(int note, int pitch_class);
