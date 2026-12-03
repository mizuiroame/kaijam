// SPDX-License-Identifier: MIT
#include "midifile.h"

#include <stdlib.h>
#include <string.h>

#define DEFAULT_TEMPO 500000u      // Microseconds per quarter note: 120 bpm.
#define VLQ_BYTES_MAX 4
#define TICK_MAX (1ull << 40)      // Ticks past this end a track: no time is that long.
#define GROW_FIRST 4096u

// An event as read, before the tracks are merged: in ticks, with its place
// in the file to keep the order of events at the same tick.
typedef struct {
    uint64_t tick;
    uint32_t order;
    uint32_t tempo;   // A tempo change (status 0): microseconds per quarter note.
    uint8_t status, a, b;
} RawEvent;

typedef struct {
    RawEvent *items;
    uint32_t count, room;
    bool cut;      // There were more than MIDI_EVENTS_MAX.
    bool failed;   // No memory for more.
} RawList;

typedef struct {
    const uint8_t *p, *end;
} Reader;

static bool rawPush(RawList *list, const RawEvent *e)
{
    if (list->count >= MIDI_EVENTS_MAX) {
        list->cut = true;
        return false;
    }
    if (list->count == list->room) {
        uint32_t room = list->room ? list->room * 2 : GROW_FIRST;
        room = room > MIDI_EVENTS_MAX ? MIDI_EVENTS_MAX : room;
        RawEvent *items = realloc(list->items, (size_t)room * sizeof(RawEvent));
        if (!items) {
            list->failed = true;
            return false;
        }
        list->items = items;
        list->room = room;
    }
    list->items[list->count] = *e;
    list->items[list->count].order = list->count;
    list->count++;
    return true;
}

static bool readByte(Reader *r, uint8_t *out)
{
    if (r->p >= r->end)
        return false;
    *out = *r->p++;
    return true;
}

// A variable-length number: up to 4 bytes of 7 bits.
static bool readVlq(Reader *r, uint32_t *out)
{
    uint32_t v = 0;
    for (int i = 0; i < VLQ_BYTES_MAX; i++) {
        uint8_t b;
        if (!readByte(r, &b))
            return false;
        v = (v << 7) | (b & 0x7Fu);
        if (!(b & 0x80)) {
            *out = v;
            return true;
        }
    }
    return false;
}

static bool skip(Reader *r, uint32_t n)
{
    if ((size_t)(r->end - r->p) < n)
        return false;
    r->p += n;
    return true;
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void keepTitle(MidiSong *song, const uint8_t *text, uint32_t n)
{
    if (song->title[0])
        return;
    size_t used = 0;
    for (uint32_t i = 0; i < n && used + 1 < sizeof(song->title); i++) {
        uint8_t c = text[i];
        if (c > 0x20 && c < 0x7F)
            song->title[used++] = (char)c;
        else if (used && song->title[used - 1] != ' ')
            song->title[used++] = ' ';  // Anything else is one space: the console's font may not have it.
    }
    while (used && song->title[used - 1] == ' ')
        used--;
    song->title[used] = '\0';
}

// A meta event, after its 0xFF. False: the track ends here.
static bool readMeta(Reader *r, uint64_t tick, int track, RawList *list, MidiSong *song)
{
    uint8_t type;
    uint32_t n;
    if (!readByte(r, &type) || !readVlq(r, &n) || (size_t)(r->end - r->p) < n)
        return false;
    const uint8_t *data = r->p;
    r->p += n;
    if (type == 0x2F)
        return false;  // End of track.
    if (type == 0x51 && n == 3) {
        uint32_t tempo = (uint32_t)data[0] << 16 | (uint32_t)data[1] << 8 | data[2];
        RawEvent e = {.tick = tick, .tempo = tempo ? tempo : DEFAULT_TEMPO};
        return rawPush(list, &e);
    }
    if (type == 0x03 && track == 0)
        keepTitle(song, data, n);
    return true;
}

static int dataBytes(uint8_t status)
{
    uint8_t type = status & 0xF0;
    return type == 0xC0 || type == 0xD0 ? 1 : 2;
}

// A channel message: its status (read, or the running one) and its data.
static bool readChannel(Reader *r, uint8_t status, uint8_t first, uint64_t tick, RawList *list)
{
    uint8_t a = first & 0x7F, b = 0;
    if (dataBytes(status) == 2) {
        if (!readByte(r, &b))
            return false;
        b &= 0x7F;
    }
    uint8_t type = status & 0xF0;
    if (type == 0x90 && b == 0)
        status = (uint8_t)(0x80 | (status & 0x0F));  // A note on at 0 is a note off.
    if (type == 0xA0 || type == 0xD0)
        return true;  // Aftertouch: not played.
    RawEvent e = {.tick = tick, .status = status, .a = a, .b = b};
    return rawPush(list, &e);
}

// One event after its delta time. False: the track ends here.
static bool readEvent(Reader *r, uint8_t *running, uint64_t tick, int track, RawList *list, MidiSong *song)
{
    uint8_t first;
    if (!readByte(r, &first))
        return false;
    if (first == 0xFF)
        return readMeta(r, tick, track, list, song);
    if (first == 0xF0 || first == 0xF7) {  // System exclusive: skipped.
        uint32_t n;
        *running = 0;
        return readVlq(r, &n) && skip(r, n);
    }
    if (first >= 0xF0) {
        song->broken = true;  // No other system message belongs in a file.
        return false;
    }
    if (first & 0x80) {
        *running = first;
        if (!readByte(r, &first))
            return false;
    } else if (!*running) {
        song->broken = true;  // Data without a status.
        return false;
    }
    return readChannel(r, *running, first, tick, list);
}

// A track's events, from offset ticks on. Returns the tick it ended at.
static uint64_t readTrack(const uint8_t *data, uint32_t size, uint64_t offset, int track, RawList *list,
                          MidiSong *song)
{
    Reader r = {data, data + size};
    uint8_t running = 0;
    uint64_t tick = offset;
    while (r.p < r.end) {
        uint32_t delta;
        if (!readVlq(&r, &delta)) {
            song->broken = true;
            break;
        }
        tick += delta;
        if (tick > TICK_MAX) {
            song->cut = true;
            break;
        }
        if (!readEvent(&r, &running, tick, track, list, song))
            break;
    }
    return tick;
}

static int byTick(const void *a, const void *b)
{
    const RawEvent *x = a, *y = b;
    if (x->tick != y->tick)
        return x->tick < y->tick ? -1 : 1;
    return x->order < y->order ? -1 : x->order > y->order;
}

typedef struct {
    bool smpte;
    uint32_t division;     // Ticks per quarter note,
    double us_per_tick;    // or, for SMPTE time, the length of a tick.
} TimeBase;

static bool readHeader(const uint8_t *data, size_t size, MidiSong *song, TimeBase *time, size_t *at)
{
    if (size < 14 || memcmp(data, "MThd", 4) != 0)
        return false;
    uint32_t length = be32(data + 4);
    if (length < 6 || length > size - 8)
        return false;
    song->format = data[8] << 8 | data[9];
    uint16_t division = (uint16_t)(data[12] << 8 | data[13]);
    if (division & 0x8000) {
        int fps = -(int)(int8_t)(division >> 8), per_frame = division & 0xFF;
        double rate = fps == 29 ? 29.97 : fps;
        time->smpte = true;
        time->us_per_tick = fps > 0 && per_frame > 0 ? 1e6 / (rate * per_frame) : 1e6 / (25.0 * 40);
    } else {
        time->division = division ? division : 96;
    }
    *at = 8 + length;
    return true;
}

// Every track's events, in one list.
static void readTracks(const uint8_t *data, size_t size, size_t at, RawList *list, MidiSong *song)
{
    uint64_t end_tick = 0;
    while (at + 8 <= size && song->tracks < MIDI_TRACKS_MAX && !list->cut && !list->failed) {
        uint32_t length = be32(data + at + 4);
        bool track = memcmp(data + at, "MTrk", 4) == 0;
        at += 8;
        if (length > size - at) {
            length = (uint32_t)(size - at);  // Cut short: what's there is read.
            song->broken = true;
        }
        if (track) {
            uint64_t offset = song->format == 2 ? end_tick : 0;  // Format 2: one after another.
            uint64_t ended = readTrack(data + at, length, offset, song->tracks, list, song);
            end_tick = ended > end_tick ? ended : end_tick;
            song->tracks++;
        }
        at += length;
    }
}

static void noteEvent(MidiSong *song, const RawEvent *e)
{
    int channel = e->status & 0x0F;
    if ((e->status & 0xF0) == 0x90) {
        song->notes++;
        song->channels |= (uint16_t)(1u << channel);
    }
}

// The merged list, in microseconds, without the tempo changes.
static bool toSong(RawList *list, const TimeBase *time, MidiSong *song)
{
    song->events = malloc((size_t)(list->count ? list->count : 1) * sizeof(MidiEvent));
    if (!song->events)
        return false;
    bool program_seen[MIDI_CHANNELS] = {0};
    uint32_t tempo = DEFAULT_TEMPO;
    bool tempo_seen = false;
    uint64_t last_tick = 0;
    double us = 0;
    for (uint32_t i = 0; i < list->count; i++) {
        const RawEvent *e = &list->items[i];
        us += time->smpte ? (double)(e->tick - last_tick) * time->us_per_tick
                          : (double)(e->tick - last_tick) * tempo / time->division;
        last_tick = e->tick;
        if (us > (double)MIDI_LENGTH_MAX_US) {
            song->cut = true;
            break;
        }
        if (!e->status) {
            tempo = e->tempo;
            if (!tempo_seen)
                song->bpm = (int)(60000000.0 / tempo + 0.5);
            tempo_seen = true;
            continue;
        }
        int channel = e->status & 0x0F;
        if ((e->status & 0xF0) == 0xC0 && !program_seen[channel]) {
            song->programs[channel] = e->a;
            program_seen[channel] = true;
        }
        noteEvent(song, e);
        song->events[song->count++] = (MidiEvent){(uint64_t)us, e->status, e->a, e->b};
    }
    song->length_us = song->count ? song->events[song->count - 1].us : 0;
    return true;
}

MidiError midiParse(const uint8_t *data, size_t size, MidiSong *out)
{
    memset(out, 0, sizeof(*out));
    out->bpm = 120;
    if (!data)
        return MIDI_NOT_MIDI;
    if (size > MIDI_FILE_MAX)
        return MIDI_TOO_BIG;
    TimeBase time = {0};
    size_t at;
    if (!readHeader(data, size, out, &time, &at)) {
        memset(out, 0, sizeof(*out));
        return MIDI_NOT_MIDI;
    }
    RawList list = {0};
    readTracks(data, size, at, &list, out);
    out->cut |= list.cut;
    if (list.count)
        qsort(list.items, list.count, sizeof(RawEvent), byTick);
    bool made = !list.failed && toSong(&list, &time, out);
    free(list.items);
    if (!made || out->notes == 0) {
        midiFree(out);
        return made ? MIDI_NO_NOTES : MIDI_NO_MEMORY;
    }
    return MIDI_OK;
}

void midiFree(MidiSong *song)
{
    free(song->events);
    memset(song, 0, sizeof(*song));
}

uint32_t midiFind(const MidiSong *song, uint64_t us)
{
    uint32_t lo = 0, hi = song->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (song->events[mid].us < us)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
