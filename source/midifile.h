// SPDX-License-Identifier: MIT
// Standard MIDI files (.mid, formats 0, 1 and 2) read into one list of
// events in time order, in microseconds at the file's own tempo. Only what
// KaiJam plays is kept: notes, programs, controllers and pitch bends. The
// files come from the card and may be broken or hostile: every length is
// checked, nothing is read past the end, a broken track ends there, and the
// sizes have limits. Pure: no files, no threads.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MIDI_FILE_MAX (4u << 20)    // Bytes: a bigger file isn't read.
#define MIDI_EVENTS_MAX 262144u     // Events kept; the rest of a longer file is left out.
#define MIDI_TRACKS_MAX 256
#define MIDI_LENGTH_MAX_US (6ull * 3600 * 1000000)  // Six hours: what comes later is left out.
#define MIDI_CHANNELS 16
#define MIDI_DRUM_CHANNEL 9         // Channel 10, as people count them.
#define MIDI_TITLE_MAX 48

typedef struct {
    uint64_t us;      // From the start.
    uint8_t status;   // 0x80 note off, 0x90 note on, 0xB0 controller, 0xC0 program, 0xE0 bend; | channel.
    uint8_t a, b;     // Its data, 0 to 127.
} MidiEvent;

typedef struct {
    MidiEvent *events;
    uint32_t count;
    uint64_t length_us;              // When the last event is.
    uint16_t channels;               // Bit c: channel c has notes.
    uint8_t programs[MIDI_CHANNELS]; // Each channel's first program.
    uint32_t notes;                  // How many notes it has.
    int format, tracks;
    int bpm;                         // Its first tempo, rounded (120 if it says none).
    bool cut;                        // Too long or too many events: the end is left out.
    bool broken;                     // A track was broken; what came before it is kept.
    char title[MIDI_TITLE_MAX];      // The first track's name, in plain ASCII; "" if none.
} MidiSong;

typedef enum {
    MIDI_OK,
    MIDI_NOT_MIDI,   // No "MThd" header.
    MIDI_TOO_BIG,
    MIDI_NO_NOTES,   // Read, but there's nothing to play.
    MIDI_NO_MEMORY,
} MidiError;

// Reads data (size bytes). On MIDI_OK, out has the song: midiFree it.
// On anything else, out is empty and needs no freeing.
MidiError midiParse(const uint8_t *data, size_t size, MidiSong *out);
void midiFree(MidiSong *song);

// The index of the first event at or after us (count if none).
uint32_t midiFind(const MidiSong *song, uint64_t us);
