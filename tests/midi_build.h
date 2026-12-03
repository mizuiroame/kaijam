// Small MIDI files made in memory, for the tests and the fuzzer.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "midifile.h"

typedef struct {
    uint8_t bytes[1 << 16];
    size_t size;
    size_t track_at;  // Where the open track's length goes.
} MidiBuild;

static inline void mbByte(MidiBuild *m, uint8_t b)
{
    if (m->size < sizeof(m->bytes))
        m->bytes[m->size++] = b;
}

static inline void mbBytes(MidiBuild *m, const void *p, size_t n)
{
    for (size_t i = 0; i < n; i++)
        mbByte(m, ((const uint8_t *)p)[i]);
}

static inline void mb32(MidiBuild *m, uint32_t v)
{
    for (int s = 24; s >= 0; s -= 8)
        mbByte(m, (uint8_t)(v >> s));
}

static inline void mbVlq(MidiBuild *m, uint32_t v)
{
    uint8_t tmp[5];
    int n = 0;
    tmp[n++] = v & 0x7F;
    while ((v >>= 7) != 0)
        tmp[n++] = (uint8_t)(0x80 | (v & 0x7F));
    while (n--)
        mbByte(m, tmp[n]);
}

static inline void mbHeader(MidiBuild *m, int format, int tracks, int division)
{
    m->size = 0;
    mbBytes(m, "MThd", 4);
    mb32(m, 6);
    uint8_t h[6] = {0, (uint8_t)format, 0, (uint8_t)tracks, (uint8_t)(division >> 8), (uint8_t)division};
    mbBytes(m, h, 6);
}

static inline void mbTrack(MidiBuild *m)
{
    mbBytes(m, "MTrk", 4);
    m->track_at = m->size;
    mb32(m, 0);
}

static inline void mbEndTrack(MidiBuild *m)
{
    mbBytes(m, "\x00\xFF\x2F\x00", 4);
    uint32_t length = (uint32_t)(m->size - m->track_at - 4);
    for (int i = 0; i < 4; i++)
        m->bytes[m->track_at + i] = (uint8_t)(length >> (24 - 8 * i));
}

static inline void mbEvent(MidiBuild *m, uint32_t delta, uint8_t status, uint8_t a, uint8_t b)
{
    mbVlq(m, delta);
    mbByte(m, status);
    mbByte(m, a);
    if ((status & 0xF0) != 0xC0 && (status & 0xF0) != 0xD0)
        mbByte(m, b);
}

static inline void mbTempo(MidiBuild *m, uint32_t delta, uint32_t us_per_quarter)
{
    mbVlq(m, delta);
    uint8_t t[6] = {0xFF, 0x51, 3, (uint8_t)(us_per_quarter >> 16), (uint8_t)(us_per_quarter >> 8),
                    (uint8_t)us_per_quarter};
    mbBytes(m, t, 6);
}

static inline void mbName(MidiBuild *m, const char *name)
{
    mbVlq(m, 0);
    mbByte(m, 0xFF);
    mbByte(m, 0x03);
    mbVlq(m, (uint32_t)strlen(name));
    mbBytes(m, name, strlen(name));
}

// What any song read must be: events in order, real statuses, data under 128.
static inline bool midiSongSane(const MidiSong *s)
{
    if (s->count > MIDI_EVENTS_MAX || (s->count && !s->events))
        return false;
    for (uint32_t i = 0; i < s->count; i++) {
        const MidiEvent *e = &s->events[i];
        uint8_t type = e->status & 0xF0;
        bool known = type == 0x80 || type == 0x90 || type == 0xB0 || type == 0xC0 || type == 0xE0;
        if (!known || e->a > 127 || e->b > 127 || (i && e->us < s->events[i - 1].us) || e->us > MIDI_LENGTH_MAX_US)
            return false;
    }
    return s->length_us == (s->count ? s->events[s->count - 1].us : 0) && memchr(s->title, 0, sizeof(s->title));
}

