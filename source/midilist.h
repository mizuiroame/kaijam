// SPDX-License-Identifier: MIT
// The MIDI files in a folder (.mid, .midi, .kar), sorted by name, and
// reading one into memory with a limit. Only files: no folders inside.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MIDI_LIST_MAX 256
#define MIDI_NAME_MAX 128  // Bytes, with its end.

typedef struct {
    char names[MIDI_LIST_MAX][MIDI_NAME_MAX];
    int count;
    bool more;  // There were more files than MIDI_LIST_MAX.
} MidiList;

// The files in folder. False if it can't be opened (count is 0).
bool midiListRead(MidiList *list, const char *folder);
// True for a name that ends in .mid, .midi or .kar (any case).
bool midiListIsMidi(const char *name);
// folder/name read whole into a block of memory (free it), up to most bytes.
// NULL if it can't be read or is bigger (*too_big says which).
uint8_t *midiListLoad(const char *folder, const char *name, size_t most, size_t *size, bool *too_big);
// "song.mid" -> "song", for the screen.
void midiListShownName(const char *name, char *out, size_t size);
