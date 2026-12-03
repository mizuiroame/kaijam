// The Piano's keys and the Pads: which note is where, and fingers that come
// down, slide, and lift, one or many at once.
#include <string.h>

#include "check.h"
#include "keys.h"

static const KeysLayout PIANO = {KEYS_PIANO, 30, 300, 1200, 300, 4};
static const KeysLayout PADS = {KEYS_DRUMS, 200, 100, 800, 560, 0};

static int center(const KeysLayout *k, int note, int *x, int *y)
{
    int w, h;
    if (!keysRect(k, note, x, y, &w, &h))
        return 0;
    *x += w / 2;
    *y += keysIsBlack(note) ? h / 2 : h - 10;
    return 1;
}

static void testLayout(void)
{
    CHECK(keysFirstNote(&PIANO) == 60 && keysNoteCount(&PIANO) == 25 && keysNote(&PIANO, 24) == 84);
    CHECK(keysNote(&PIANO, 25) == -1 && keysNote(&PIANO, -1) == -1);
    for (int n = 0; n < keysNoteCount(&PIANO); n++) {  // Every key's middle is that key.
        int note = keysNote(&PIANO, n), x, y;
        CHECK(center(&PIANO, note, &x, &y) && keysNoteAt(&PIANO, x, y) == note);
    }
    int x, y, w, h;
    CHECK(keysRect(&PIANO, 61, &x, &y, &w, &h) && h == 180 && keysIsBlack(61) && !keysIsBlack(64));
    CHECK(keysNoteAt(&PIANO, x + w / 2, 300 + 250) == 60 || keysNoteAt(&PIANO, x + w / 2, 300 + 250) == 62);
    CHECK(!keysRect(&PIANO, 59, &x, &y, &w, &h) && !keysRect(&PIANO, 85, &x, &y, &w, &h));
    CHECK(keysNoteAt(&PIANO, 29, 400) == -1 && keysNoteAt(&PIANO, 1230, 400) == -1 && keysNoteAt(&PIANO, 600, 299) == -1);
    CHECK(keysNoteAt(&PIANO, 31, 590) == 60 && keysNoteAt(&PIANO, 1229, 590) == 84);
    KeysLayout low = PIANO;
    low.octave = KEYS_OCTAVE_MIN;
    CHECK(keysFirstNote(&low) == 24 && keysNoteAt(&low, 31, 590) == 24);
    CHECK(keysFirstNote(&PADS) == 49 && keysNoteCount(&PADS) == KEYS_PADS);
    CHECK(keysNoteAt(&PADS, 201, 101) == 49 && keysNoteAt(&PADS, 999, 659) == 70 && keysNoteAt(&PADS, 250, 600) == 36);
    for (int n = 0; n < KEYS_PADS; n++) {
        int note = keysNote(&PADS, n);
        CHECK(center(&PADS, note, &x, &y) && keysNoteAt(&PADS, x, y) == note);
    }
    CHECK(!keysRect(&PADS, 60, &x, &y, &w, &h));
    KeysLayout none = {0}, back;
    CHECK(keysNoteAt(&none, 10, 10) == -1 && keysNoteCount(&none) == 0);
    keysUnpack(keysPack(&PIANO), &back);
    CHECK(memcmp(&back, &PIANO, sizeof(back)) == 0);
    keysUnpack(keysPack(&PADS), &back);
    CHECK(memcmp(&back, &PADS, sizeof(back)) == 0);
}

static int play(KeysTracker *t, const KeysLayout *k, const LiveFinger *f, int count, KeysEvent *out)
{
    return keysUpdate(t, k, f, count, out);
}

static void testFingers(void)
{
    KeysTracker t = {0};
    KeysEvent e[KEYS_EVENTS];
    int cx, cy, dx, dy, ex, ey;
    center(&PIANO, 60, &cx, &cy);
    center(&PIANO, 62, &dx, &dy);
    center(&PIANO, 64, &ex, &ey);
    LiveFinger a = {1, cx, cy}, b = {2, ex, ey};
    CHECK(play(&t, &PIANO, &a, 1, e) == 1 && e[0].note == 60 && e[0].on);
    CHECK(play(&t, &PIANO, &a, 1, e) == 0);  // Still held.
    uint64_t held[2];
    keysHeld(&t, held);
    CHECK(held[0] == 1ull << 60 && held[1] == 0);
    CHECK(play(&t, &PIANO, (LiveFinger[]){a, b}, 2, e) == 1 && e[0].note == 64 && e[0].on);  // A chord.
    LiveFinger slid = {1, dx, dy};  // Glissando: off C, on D.
    CHECK(play(&t, &PIANO, (LiveFinger[]){slid, b}, 2, e) == 2 && e[0].note == 60 && !e[0].on && e[1].note == 62 &&
          e[1].on);
    LiveFinger same = {3, dx, dy};  // Two fingers on D: it goes off with the last.
    CHECK(play(&t, &PIANO, (LiveFinger[]){slid, b, same}, 3, e) == 1 && e[0].note == 62 && e[0].on);
    CHECK(play(&t, &PIANO, (LiveFinger[]){b, same}, 2, e) == 0);
    LiveFinger away = {3, 5, 5};  // Off the keys: it lets go.
    CHECK(play(&t, &PIANO, (LiveFinger[]){b, away}, 2, e) == 1 && e[0].note == 62 && !e[0].on);
    LiveFinger back = {3, dx, dy};  // And back on: a finger already down doesn't play from outside.
    CHECK(play(&t, &PIANO, (LiveFinger[]){b, back}, 2, e) == 1 && e[0].note == 62 && e[0].on);
    KeysLayout up = PIANO;
    up.octave = 5;  // The keys change: everything lets go.
    int n = play(&t, &up, (LiveFinger[]){b, back}, 2, e);
    CHECK(n == 4 && !e[0].on && !e[1].on && e[2].on && e[3].on && e[2].note == 76);
    CHECK(play(&t, &up, NULL, 0, e) == 2 && !e[0].on && !e[1].on);
    keysHeld(&t, held);
    CHECK(held[0] == 0 && held[1] == 0 && t.count == 0);
}

static void testPadsAndCrowd(void)
{
    KeysTracker t = {0};
    KeysEvent e[KEYS_EVENTS];
    int kx, ky, sx, sy;
    center(&PADS, 36, &kx, &ky);
    center(&PADS, 38, &sx, &sy);
    LiveFinger hit = {5, kx, ky}, moved = {5, sx, sy};
    CHECK(play(&t, &PADS, &hit, 1, e) == 1 && e[0].note == 36 && e[0].on);
    CHECK(play(&t, &PADS, &moved, 1, e) == 0);  // Pads don't slide.
    CHECK(play(&t, &PADS, NULL, 0, e) == 1 && e[0].note == 36 && !e[0].on);
    LiveFinger crowd[LIVE_FINGERS + 4];
    for (int i = 0; i < LIVE_FINGERS + 4; i++)
        crowd[i] = (LiveFinger){(uint32_t)(100 + i), 210 + i * 30, 110 + (i % 4) * 140};
    int n = play(&t, &PADS, crowd, LIVE_FINGERS + 4, e);
    CHECK(n > 0 && n <= KEYS_EVENTS && t.count == LIVE_FINGERS);
    CHECK(play(&t, &PADS, crowd, -3, e) == n);  // All lift: one off per note.
    KeysLayout none = {0};
    CHECK(play(&t, &PADS, crowd, 2, e) == 2 && play(&t, &none, crowd, 2, e) == 2 && !e[0].on);
    CHECK(play(&t, &none, crowd, 2, e) == 0);
}

void testKeys(void)
{
    testLayout();
    testFingers();
    testPadsAndCrowd();
}
