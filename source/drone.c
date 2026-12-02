// SPDX-License-Identifier: MIT
#include "drone.h"

#include "lang.h"
#include "tuning.h"

#define OCTAVE 12

int droneNotes(int chord, int root, int out[DRONE_NOTES_MAX])
{
    static const int INTERVALS[DRONE_CHORDS][DRONE_NOTES_MAX] = {{0}, {0, 7}, {0, 4, 7}, {0, 3, 7}};
    static const int COUNTS[DRONE_CHORDS] = {1, 2, 3, 3};
    if (chord < 0 || chord >= DRONE_CHORDS)
        chord = DRONE_SINGLE;
    for (int i = 0; i < COUNTS[chord]; i++) {
        int note = root + INTERVALS[chord][i];
        out[i] = note > TUNING_NOTE_MAX ? note - OCTAVE : note;
    }
    return COUNTS[chord];
}

float droneLevel(int count)
{
    static const float LEVELS[DRONE_NOTES_MAX] = {1.0f, 0.62f, 0.48f};
    return count >= 1 && count <= DRONE_NOTES_MAX ? LEVELS[count - 1] : 1.0f;
}

const char *droneName(int chord)
{
    static const char *const NAMES[DRONE_CHORDS] = {N_("Note alone"), N_("Root and fifth"), N_("Major chord"),
                                                     N_("Minor chord")};
    return chord >= 0 && chord < DRONE_CHORDS ? T(NAMES[chord]) : "";
}
