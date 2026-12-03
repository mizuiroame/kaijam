// SPDX-License-Identifier: MIT
// Plays a MidiSong on the sound thread, on the engine's own count of
// samples: each event sounds at its sample, whatever the size of the
// buffers. A tempo change (speed) or a jump starts counting again from the
// sample it happens at, so nothing drifts. Pure: the engine calls it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gm.h"
#include "midifile.h"

#define PLAYER_SPEED_MIN 0.25
#define PLAYER_SPEED_MAX 2.0
#define PLAYER_SONG_MASK 0xFFFFu  // The song's channels, of the synth's.

typedef struct {
    const MidiSong *song;
    uint32_t next;          // The next event.
    bool playing, loop;
    double speed;           // 1 as written.
    uint64_t anchor_frame;  // The sample where the song was at anchor_us.
    double anchor_us;
    double next_frame;      // When the next event is due.
    uint16_t muted;         // Bit c: channel c isn't heard.
} MidiPlayer;

void playerInit(MidiPlayer *p);
// A song (or NULL) in place of the last, stopped at its start.
void playerSetSong(MidiPlayer *p, const MidiSong *song, GmSynth *gm);
void playerPlay(MidiPlayer *p, uint64_t frame);
// Stopped where it is; its notes fade out.
void playerPause(MidiPlayer *p, uint64_t frame, GmSynth *gm);
// To us, with the programs and controllers it would have there.
void playerSeek(MidiPlayer *p, uint64_t us, uint64_t frame, GmSynth *gm);
void playerSetSpeed(MidiPlayer *p, double speed, uint64_t frame);
void playerSetMuted(MidiPlayer *p, uint16_t muted, GmSynth *gm);
// Where it is at that sample, in the song's microseconds.
uint64_t playerPosition(const MidiPlayer *p, uint64_t frame);
// Every event due by frame, to gm. At the end it stops there, or starts again if it loops.
void playerRun(MidiPlayer *p, uint64_t frame, GmSynth *gm);
