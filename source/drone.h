// SPDX-License-Identifier: MIT
// The Tones drone: the note alone, or with its fifth, or a major or minor chord on it.
#ifndef DRONE_H
#define DRONE_H

#define DRONE_NOTES_MAX 3

typedef enum {
    DRONE_SINGLE,
    DRONE_FIFTH,  // Root and fifth.
    DRONE_MAJOR,
    DRONE_MINOR,
    DRONE_CHORDS,
} DroneChord;

// The notes (MIDI) to play on root, root first; how many. Anything above the
// tuning's range goes an octave down. An unknown chord is the note alone.
int droneNotes(int chord, int root, int out[DRONE_NOTES_MAX]);
// Each note's level when count sound together, so the drone is about as loud as one note.
float droneLevel(int count);
// Its name, translated; "" for none.
const char *droneName(int chord);

#endif
