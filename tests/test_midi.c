// MIDI files: read right in time order and tempo, and broken or hostile
// ones never read past their end (ASan watches) nor give events out of order.
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "midi_build.h"
#include "midifile.h"

static MidiBuild g_m;

// A C major scale, a quarter note each, at 120 bpm with 480 ticks a quarter.
static void scale(MidiBuild *m)
{
    static const uint8_t NOTES[8] = {60, 62, 64, 65, 67, 69, 71, 72};
    mbHeader(m, 0, 1, 480);
    mbTrack(m);
    mbName(m, "Scale\x01 in C   ");
    mbEvent(m, 0, 0xC0, 0, 0);
    for (int i = 0; i < 8; i++) {
        mbEvent(m, 0, 0x90, NOTES[i], 100);
        mbEvent(m, 480, 0x80, NOTES[i], 0);
    }
    mbEndTrack(m);
}

static void testScale(void)
{
    MidiSong s;
    scale(&g_m);
    CHECK(midiParse(g_m.bytes, g_m.size, &s) == MIDI_OK);
    CHECK(s.count == 17 && s.notes == 8 && s.channels == 1 && s.bpm == 120 && !s.broken && !s.cut);
    CHECK(strcmp(s.title, "Scale in C") == 0);
    CHECK(s.events[0].status == 0xC0 && s.events[1].status == 0x90 && s.events[1].a == 60);
    CHECK(s.events[2].us == 500000 && s.events[2].status == 0x80);
    CHECK(s.length_us == 4000000);
    CHECK(midiFind(&s, 0) == 0 && midiFind(&s, 500000) == 2 && midiFind(&s, 500001) == 4 &&
          midiFind(&s, 9000000) == s.count);
    midiFree(&s);
    CHECK(s.events == NULL && s.count == 0);
}

// Format 1: the tempo map is in the first track, the notes in others.
static void tracks(MidiBuild *m)
{
    mbHeader(m, 1, 3, 96);
    mbTrack(m);
    mbTempo(m, 0, 1000000);   // 60 bpm,
    mbTempo(m, 96, 250000);   // and 240 after one quarter.
    mbEndTrack(m);
    mbTrack(m);
    mbEvent(m, 0, 0x90, 60, 90);
    mbVlq(m, 192);            // Running status: no status byte.
    mbByte(m, 60);
    mbByte(m, 0);             // A note on at 0 is a note off.
    mbEndTrack(m);
    mbTrack(m);
    mbEvent(m, 96, 0x99, 36, 120);
    mbVlq(m, 0);              // System exclusive, skipped.
    mbBytes(m, "\xF0\x03\x01\x02\xF7", 5);
    mbEvent(m, 0, 0xE9, 0, 64);
    mbEvent(m, 0, 0xA9, 36, 10);  // Aftertouch: left out.
    mbEndTrack(m);
}

static void testTempoAndTracks(void)
{
    MidiBuild *m = &g_m;
    MidiSong s;
    tracks(m);
    CHECK(midiParse(m->bytes, m->size, &s) == MIDI_OK);
    CHECK(s.format == 1 && s.tracks == 3 && s.bpm == 60 && s.channels == ((1u << 0) | (1u << 9)));
    CHECK(s.count == 4);
    CHECK(s.events[0].us == 0 && s.events[0].status == 0x90);
    CHECK(s.events[1].us == 1000000 && s.events[1].status == 0x99);
    CHECK(s.events[2].us == 1000000 && s.events[2].status == 0xE9 && s.events[2].b == 64);
    CHECK(s.events[3].us == 1250000 && s.events[3].status == 0x80);  // 96 ticks more at 240 bpm.
    midiFree(&s);
}

static void testFormatTwoAndSmpte(void)
{
    MidiBuild *m = &g_m;
    MidiSong s;
    mbHeader(m, 2, 2, 96);
    for (int t = 0; t < 2; t++) {
        mbTrack(m);
        mbEvent(m, 0, 0x90, 60, 90);
        mbEvent(m, 96, 0x80, 60, 0);
        mbEndTrack(m);
    }
    CHECK(midiParse(m->bytes, m->size, &s) == MIDI_OK);
    CHECK(s.count == 4 && s.events[2].us == 500000 && s.events[3].us == 1000000);  // One after the other.
    midiFree(&s);
    mbHeader(m, 0, 1, 0xE728);  // 25 frames a second, 40 ticks a frame: a tick is 1 ms.
    mbTrack(m);
    mbEvent(m, 0, 0x90, 60, 90);
    mbEvent(m, 250, 0x80, 60, 0);
    mbEndTrack(m);
    CHECK(midiParse(m->bytes, m->size, &s) == MIDI_OK && s.events[1].us == 250000);
    midiFree(&s);
}

static void testBroken(void)
{
    MidiSong s;
    CHECK(midiParse(NULL, 0, &s) == MIDI_NOT_MIDI);
    CHECK(midiParse((const uint8_t *)"RIFF0000WAVEfmt ", 16, &s) == MIDI_NOT_MIDI && s.events == NULL);
    scale(&g_m);
    CHECK(midiParse(g_m.bytes, 13, &s) == MIDI_NOT_MIDI);
    CHECK(midiParse(g_m.bytes, MIDI_FILE_MAX + 1, &s) == MIDI_TOO_BIG);
    // Cut in the middle: the notes before are kept.
    CHECK(midiParse(g_m.bytes, g_m.size - 20, &s) == MIDI_OK && s.broken && s.notes >= 5);
    midiFree(&s);
    // A header that says it's longer than the file.
    scale(&g_m);
    g_m.bytes[7] = 0xFF;
    CHECK(midiParse(g_m.bytes, g_m.size, &s) == MIDI_NOT_MIDI);
    // Only a tempo: nothing to play.
    mbHeader(&g_m, 0, 1, 96);
    mbTrack(&g_m);
    mbTempo(&g_m, 0, 400000);
    mbEndTrack(&g_m);
    CHECK(midiParse(g_m.bytes, g_m.size, &s) == MIDI_NO_NOTES && s.events == NULL);
    // Data with no status before it.
    mbHeader(&g_m, 0, 1, 96);
    mbTrack(&g_m);
    mbBytes(&g_m, "\x00\x3C\x40", 3);
    mbEndTrack(&g_m);
    CHECK(midiParse(g_m.bytes, g_m.size, &s) == MIDI_NO_NOTES);
    // A delta time of five bytes.
    mbHeader(&g_m, 0, 1, 96);
    mbTrack(&g_m);
    mbEvent(&g_m, 0, 0x90, 60, 90);
    mbBytes(&g_m, "\xFF\xFF\xFF\xFF\x7F\x80\x3C\x00", 8);
    mbEndTrack(&g_m);
    CHECK(midiParse(g_m.bytes, g_m.size, &s) == MIDI_OK && s.broken && s.count == 1);
    midiFree(&s);
}

// Far too many events, or far too long: the end is left out, the rest plays.
static void testLimits(void)
{
    static uint8_t big[MIDI_EVENTS_MAX * 3 + 64];
    memcpy(big, "MThd\0\0\0\6\0\0\0\1\0\x60MTrk\0\0\0\0\x00\x90\x3C\x40", 26);
    size_t n = 26;
    for (uint32_t i = 0; i < MIDI_EVENTS_MAX; i++, n += 3)  // Running status: off, then on again.
        memcpy(big + n, i % 2 ? "\x00\x3C\x40" : "\x01\x3C\x00", 3);
    uint32_t length = (uint32_t)(n - 22);
    for (int i = 0; i < 4; i++)
        big[18 + i] = (uint8_t)(length >> (24 - 8 * i));
    MidiSong s;
    CHECK(midiParse(big, n, &s) == MIDI_OK && s.cut && s.count == MIDI_EVENTS_MAX);
    midiFree(&s);
    mbHeader(&g_m, 0, 1, 1);
    mbTrack(&g_m);
    mbTempo(&g_m, 0, 0xFFFFFF);  // 16.7 s a tick.
    mbEvent(&g_m, 0, 0x90, 60, 90);
    mbEvent(&g_m, 0x0FFFFFFF, 0x80, 60, 0);
    mbEndTrack(&g_m);
    CHECK(midiParse(g_m.bytes, g_m.size, &s) == MIDI_OK && s.cut && s.count == 1);
    midiFree(&s);
}

// A few thousand changed files here; tests/fuzz_midi.c runs a million.
static void testMutations(void)
{
    static uint8_t copy[sizeof(g_m.bytes)];
    srand(7);
    int sane = 0, total = 3000;
    for (int i = 0; i < total; i++) {
        if (i % 2)
            scale(&g_m);
        else
            tracks(&g_m);
        size_t n = g_m.size;
        memcpy(copy, g_m.bytes, n);
        for (int k = 1 + rand() % 8; k > 0; k--)
            copy[rand() % n] = (uint8_t)rand();
        size_t cut = rand() % 4 ? n : (size_t)rand() % (n + 1);
        uint8_t *exact = malloc(cut ? cut : 1);  // Its own block: a read past the end is caught.
        memcpy(exact, copy, cut);
        MidiSong s;
        MidiError err = midiParse(exact, cut, &s);
        sane += err == MIDI_OK ? midiSongSane(&s) : s.events == NULL && s.count == 0;
        midiFree(&s);
        free(exact);
    }
    CHECK(sane == total);
}

void testMidi(void)
{
    testScale();
    testTempoAndTracks();
    testFormatTwoAndSmpte();
    testBroken();
    testLimits();
    testMutations();
}
