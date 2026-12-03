// SPDX-License-Identifier: MIT
#include "midiplayer.h"

#include <string.h>

#define US_PER_SECOND 1e6
#define LOOP_MIN_US 100000  // A shorter song doesn't loop: it would be all at once, again and again.

void playerInit(MidiPlayer *p)
{
    memset(p, 0, sizeof(*p));
    p->speed = 1.0;
}

static void schedule(MidiPlayer *p)
{
    if (!p->song || p->next >= p->song->count) {
        p->next_frame = 0;
        return;
    }
    double us = (double)p->song->events[p->next].us - p->anchor_us;
    p->next_frame = (double)p->anchor_frame + us * GM_RATE / US_PER_SECOND / p->speed;
}

// The song's channels as at its start: their notes fade out.
static void resetChannels(MidiPlayer *p, GmSynth *gm)
{
    gmRelease(gm, PLAYER_SONG_MASK);
    for (int c = 0; c < GM_SONG_CHANNELS; c++)
        gm->channels[c] = (GmChannel){.volume = 100, .expression = 127, .drums = c == MIDI_DRUM_CHANNEL,
                                      .muted = (p->muted >> c) & 1u};
}

void playerSetSong(MidiPlayer *p, const MidiSong *song, GmSynth *gm)
{
    uint16_t muted = p->muted;
    bool loop = p->loop;
    double speed = p->speed;
    playerInit(p);
    p->song = song;
    p->loop = loop;
    p->speed = speed;
    p->muted = song ? muted : 0;
    resetChannels(p, gm);
}

uint64_t playerPosition(const MidiPlayer *p, uint64_t frame)
{
    if (!p->song)
        return 0;
    double us = p->anchor_us;
    if (p->playing && frame > p->anchor_frame)
        us += (double)(frame - p->anchor_frame) * US_PER_SECOND / GM_RATE * p->speed;
    double end = (double)p->song->length_us;
    return (uint64_t)(us < end ? us : end);
}

static void anchor(MidiPlayer *p, uint64_t frame)
{
    p->anchor_us = (double)playerPosition(p, frame);
    p->anchor_frame = frame;
}

void playerPlay(MidiPlayer *p, uint64_t frame)
{
    if (!p->song || p->playing)
        return;
    if (p->next >= p->song->count) {  // At the end: from the start.
        p->anchor_us = 0;
        p->next = 0;
    }
    p->anchor_frame = frame;
    p->playing = true;
    schedule(p);
}

void playerPause(MidiPlayer *p, uint64_t frame, GmSynth *gm)
{
    if (!p->playing)
        return;
    anchor(p, frame);
    p->playing = false;
    gmRelease(gm, PLAYER_SONG_MASK);
}

void playerSeek(MidiPlayer *p, uint64_t us, uint64_t frame, GmSynth *gm)
{
    if (!p->song)
        return;
    us = us < p->song->length_us ? us : p->song->length_us;
    resetChannels(p, gm);
    uint32_t at = midiFind(p->song, us);
    for (uint32_t i = 0; i < at; i++) {  // Programs, controllers and bends as they'd be there; no notes.
        const MidiEvent *e = &p->song->events[i];
        uint8_t type = e->status & 0xF0;
        if (type != 0x80 && type != 0x90)
            gmMessage(gm, e->status, e->a, e->b);
    }
    gmRelease(gm, PLAYER_SONG_MASK);  // A pedal held there is let go.
    p->next = at;
    p->anchor_us = (double)us;
    p->anchor_frame = frame;
    schedule(p);
}

void playerSetSpeed(MidiPlayer *p, double speed, uint64_t frame)
{
    if (!(speed >= PLAYER_SPEED_MIN))
        speed = PLAYER_SPEED_MIN;  // Not a number too.
    speed = speed > PLAYER_SPEED_MAX ? PLAYER_SPEED_MAX : speed;
    anchor(p, frame);
    p->speed = speed;
    schedule(p);
}

void playerSetMuted(MidiPlayer *p, uint16_t muted, GmSynth *gm)
{
    uint16_t now_muted = muted & (uint16_t)~p->muted;
    p->muted = muted;
    for (int c = 0; c < GM_SONG_CHANNELS; c++)
        gm->channels[c].muted = (muted >> c) & 1u;
    gmRelease(gm, now_muted);
}

void playerRun(MidiPlayer *p, uint64_t frame, GmSynth *gm)
{
    if (!p->playing || (double)frame < p->next_frame)
        return;
    const MidiSong *s = p->song;
    while (p->next < s->count && (double)frame >= p->next_frame) {
        const MidiEvent *e = &s->events[p->next++];
        gmMessage(gm, e->status, e->a, e->b);
        schedule(p);
    }
    if (p->next < s->count)
        return;
    if (p->loop && s->length_us >= LOOP_MIN_US) {
        playerSeek(p, 0, frame, gm);
        playerRun(p, frame, gm);  // The start's events at this same sample.
        return;
    }
    p->anchor_us = (double)s->length_us;
    p->anchor_frame = frame;
    p->playing = false;
    gmKeysUp(gm, PLAYER_SONG_MASK);  // A note never let go is, now; the last ones ring out.
}
