// A fuzzer for MIDI files, built with ASan and UBSan: valid files, changed a
// little or a lot (bytes, lengths, cuts, pieces of other files), and random
// bytes, read with midiParse; what reads is then played through the player
// and the instruments, jumping, changing speed and looping. Any read past
// the end, overflow or bad value stops it with the case's number.
//   make -C tests fuzz            a million cases
//   make -C tests fuzz FUZZ=5000  another count
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gm.h"
#include "midi_build.h"
#include "midifile.h"
#include "midiplayer.h"

#define SEEDS 4
#define CASE_MAX 4096

static MidiBuild g_seeds[SEEDS];
static GmSynth g_gm;
static uint64_t g_rng = 0x2545F4914F6CDD1Dull;

static uint32_t rnd(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return (uint32_t)(g_rng >> 16);
}

static void makeSeeds(void)
{
    MidiBuild *m = &g_seeds[0];  // Format 0: notes, a program, a pedal, a bend, a name.
    mbHeader(m, 0, 1, 96);
    mbTrack(m);
    mbName(m, "seed");
    mbEvent(m, 0, 0xC0, 5, 0);
    for (int i = 0; i < 12; i++) {
        mbEvent(m, 0, 0x90, (uint8_t)(48 + i), 90);
        mbEvent(m, 0, 0xB0, 64, i % 2 ? 0 : 127);
        mbEvent(m, 24, 0xE0, 0, (uint8_t)(64 + i));
        mbEvent(m, 24, 0x80, (uint8_t)(48 + i), 0);
    }
    mbEndTrack(m);
    m = &g_seeds[1];  // Format 1: a tempo map, drums, and running status.
    mbHeader(m, 1, 2, 480);
    mbTrack(m);
    mbTempo(m, 0, 600000);
    mbTempo(m, 960, 300000);
    mbEndTrack(m);
    mbTrack(m);
    mbEvent(m, 0, 0x99, 36, 100);
    for (int i = 0; i < 16; i++) {
        mbVlq(m, 120);
        mbByte(m, (uint8_t)(36 + i % 12));
        mbByte(m, (uint8_t)(i % 3 ? 90 : 0));
    }
    mbEndTrack(m);
    m = &g_seeds[2];  // Format 2, with system exclusive.
    mbHeader(m, 2, 2, 120);
    for (int t = 0; t < 2; t++) {
        mbTrack(m);
        mbVlq(m, 0);
        mbBytes(m, "\xF0\x05\x7E\x7F\x09\x01\xF7", 7);
        mbEvent(m, 0, 0x91, 60, 80);
        mbEvent(m, 60, 0x81, 60, 0);
        mbEndTrack(m);
    }
    m = &g_seeds[3];  // SMPTE time.
    mbHeader(m, 0, 1, 0xE250);
    mbTrack(m);
    mbEvent(m, 0, 0x90, 70, 80);
    mbEvent(m, 1000, 0x80, 70, 0);
    mbEndTrack(m);
}

static size_t mutate(uint8_t *out)
{
    const MidiBuild *seed = &g_seeds[rnd() % SEEDS];
    size_t n = seed->size;
    memcpy(out, seed->bytes, n);
    for (int k = 1 + (int)(rnd() % 10); k > 0; k--) {
        size_t at = n ? rnd() % n : 0;
        switch (rnd() % 7) {
        case 0: out[at] = (uint8_t)rnd(); break;
        case 1: out[at] ^= (uint8_t)(1u << (rnd() % 8)); break;
        case 2: out[at] = (uint8_t[]){0x00, 0x7F, 0x80, 0xFF, 0xF0, 0xF7, 0x2F, 0x51}[rnd() % 8]; break;
        case 3:  // A chunk's length, made huge or tiny.
            if (n > 22)
                memcpy(out + (rnd() % 2 ? 18 : 4), (uint8_t[][4]){{0xFF, 0xFF, 0xFF, 0xFF}, {0, 0, 0, 1}}[rnd() % 2], 4);
            break;
        case 4: n = at; break;  // Cut.
        case 5:  // A piece of another seed, pasted in.
            if (n + 64 < CASE_MAX) {
                const MidiBuild *other = &g_seeds[rnd() % SEEDS];
                size_t from = rnd() % other->size, len = 1 + rnd() % 32;
                len = from + len > other->size ? other->size - from : len;
                memmove(out + at + len, out + at, n - at);
                memcpy(out + at, other->bytes + from, len);
                n += len;
            }
            break;
        default:  // Bytes taken out.
            if (n > 1) {
                size_t len = 1 + rnd() % (n - at);
                memmove(out + at, out + at + len, n - at - len);
                n -= len;
            }
            break;
        }
    }
    return n;
}

static size_t randomBytes(uint8_t *out)
{
    size_t n = rnd() % 512;
    for (size_t i = 0; i < n; i++)
        out[i] = (uint8_t)rnd();
    if (n >= 14 && rnd() % 2)
        memcpy(out, "MThd\0\0\0\6", 8);  // Past the header, at least.
    return n;
}

// Played in jumps of samples, with a few samples heard at each.
static bool play(const MidiSong *song)
{
    MidiPlayer p;
    playerInit(&p);
    gmReset(&g_gm);
    playerSetSong(&p, song, &g_gm);
    p.loop = rnd() % 2;
    playerPlay(&p, 0);
    uint64_t frame = 0;
    for (int step = 0; step < 200; step++) {
        frame += 1 + rnd() % 4000;
        playerRun(&p, frame, &g_gm);
        for (int i = 0; i < 8; i++)
            if (!isfinite(gmNext(&g_gm)))
                return false;
        switch (rnd() % 40) {
        case 0: playerSeek(&p, (uint64_t)rnd() * 64, frame, &g_gm); break;
        case 1: playerSetSpeed(&p, (rnd() % 300) / 100.0, frame); break;
        case 2: playerSetMuted(&p, (uint16_t)rnd(), &g_gm); break;
        case 3: playerPause(&p, frame, &g_gm); break;
        case 4: playerPlay(&p, frame); break;
        default: break;
        }
        if (playerPosition(&p, frame) > song->length_us || gmVoicesOn(&g_gm) > GM_VOICES)
            return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    long cases = argc > 1 ? atol(argv[1]) : 100000;
    static uint8_t data[CASE_MAX + 64];
    long read = 0, played = 0;
    gmInit();
    makeSeeds();
    for (long i = 0; i < cases; i++) {
        size_t n = rnd() % 8 ? mutate(data) : randomBytes(data);
        uint8_t *exact = malloc(n ? n : 1);  // Its own block: ASan catches a read past it.
        memcpy(exact, data, n);
        MidiSong song;
        MidiError err = midiParse(exact, n, &song);
        bool ok = err == MIDI_OK ? midiSongSane(&song) : song.events == NULL && song.count == 0;
        if (ok && err == MIDI_OK) {
            read++;
            if (i % 8 == 0) {
                ok = play(&song);
                played++;
            }
        }
        midiFree(&song);
        free(exact);
        if (!ok) {
            printf("case %ld (%zu bytes): wrong\n", i, n);
            return 1;
        }
    }
    printf("%ld cases: %ld read as songs, %ld of them played; no problem\n", cases, read, played);
    return 0;
}
