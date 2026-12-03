// SPDX-License-Identifier: MIT
#include "keys.h"

#include <string.h>

#define FIELD_MASK 0xFFFu
#define BLACK_WIDTH 62  // Percent of a white key.

// A kit's pads, from the top left: what a drummer reaches for first.
static const uint8_t PAD_NOTES[KEYS_PADS] = {
    49, 51, 42, 46,  // Crash, ride, closed and open hi-hat.
    50, 47, 45, 56,  // High, middle, low tom, cowbell.
    38, 37, 39, 54,  // Snare, rim, clap, tambourine.
    36, 62, 64, 70,  // Kick, high and low conga, maracas.
};

// The white keys' place in an octave, and the black one after each (if any).
static const int WHITE_SEMITONE[7] = {0, 2, 4, 5, 7, 9, 11};

bool keysIsBlack(int note)
{
    int s = ((note % 12) + 12) % 12;
    return s == 1 || s == 3 || s == 6 || s == 8 || s == 10;
}

static int whiteNote(const KeysLayout *k, int white)
{
    return 12 * (k->octave + 1) + 12 * (white / 7) + WHITE_SEMITONE[white % 7];
}

// Which white key a note is, or the one before a black note.
static int whiteIndex(const KeysLayout *k, int note)
{
    int from = note - 12 * (k->octave + 1);
    if (from < 0)
        return -1;
    int octave = from / 12, s = from % 12, w = 0;
    while (w < 6 && WHITE_SEMITONE[w + 1] <= s)
        w++;
    return octave * 7 + w;
}

int keysFirstNote(const KeysLayout *k)
{
    return k->kind == KEYS_PIANO ? 12 * (k->octave + 1) : PAD_NOTES[0];
}

int keysNoteCount(const KeysLayout *k)
{
    return k->kind == KEYS_PIANO ? whiteNote(k, KEYS_WHITE - 1) - keysFirstNote(k) + 1
           : k->kind == KEYS_DRUMS ? KEYS_PADS
                                   : 0;
}

int keysNote(const KeysLayout *k, int n)
{
    if (n < 0 || n >= keysNoteCount(k))
        return -1;
    return k->kind == KEYS_PIANO ? keysFirstNote(k) + n : PAD_NOTES[n];
}

static bool padRect(const KeysLayout *k, int pad, int *x, int *y, int *w, int *h)
{
    int rows = KEYS_PADS / KEYS_PAD_COLUMNS, col = pad % KEYS_PAD_COLUMNS, row = pad / KEYS_PAD_COLUMNS;
    *x = k->x + k->w * col / KEYS_PAD_COLUMNS;
    *y = k->y + k->h * row / rows;
    *w = k->x + k->w * (col + 1) / KEYS_PAD_COLUMNS - *x;
    *h = k->y + k->h * (row + 1) / rows - *y;
    return true;
}

bool keysRect(const KeysLayout *k, int note, int *x, int *y, int *w, int *h)
{
    if (k->kind == KEYS_DRUMS) {
        for (int i = 0; i < KEYS_PADS; i++)
            if (PAD_NOTES[i] == note)
                return padRect(k, i, x, y, w, h);
        return false;
    }
    if (k->kind != KEYS_PIANO || note < keysFirstNote(k) || note >= keysFirstNote(k) + keysNoteCount(k))
        return false;
    int white = whiteIndex(k, note);
    int left = k->x + k->w * white / KEYS_WHITE, right = k->x + k->w * (white + 1) / KEYS_WHITE;
    if (!keysIsBlack(note)) {
        *x = left, *y = k->y, *w = right - left, *h = k->h;
        return true;
    }
    int bw = (right - left) * BLACK_WIDTH / 100;
    *x = right - bw / 2, *y = k->y, *w = bw, *h = k->h * KEYS_BLACK_DEPTH / 100;
    return true;
}

static bool inside(int x, int y, int rx, int ry, int rw, int rh)
{
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

int keysNoteAt(const KeysLayout *k, int x, int y)
{
    if (k->kind == KEYS_NONE || k->w <= 0 || k->h <= 0 || !inside(x, y, k->x, k->y, k->w, k->h))
        return -1;
    if (k->kind == KEYS_DRUMS) {
        int col = (x - k->x) * KEYS_PAD_COLUMNS / k->w, row = (y - k->y) * (KEYS_PADS / KEYS_PAD_COLUMNS) / k->h;
        return PAD_NOTES[row * KEYS_PAD_COLUMNS + col];
    }
    int white = (x - k->x) * KEYS_WHITE / k->w, note = whiteNote(k, white);
    for (int black = note - 1; black <= note + 1; black += 2) {
        int bx, by, bw, bh;
        if (keysIsBlack(black) && keysRect(k, black, &bx, &by, &bw, &bh) && inside(x, y, bx, by, bw, bh))
            return black;
    }
    return note;
}

static int heldBy(const KeysTracker *t, int note)
{
    int n = 0;
    for (int i = 0; i < t->count; i++)
        n += t->note[i] == note;
    return n;
}

static int find(const KeysTracker *t, uint32_t id)
{
    for (int i = 0; i < t->count; i++)
        if (t->id[i] == id)
            return i;
    return -1;
}

// Everything lets go: the layout moved, or the keys went away.
static int releaseAll(KeysTracker *t, KeysEvent *out)
{
    int n = 0;
    for (int i = 0; i < t->count; i++) {
        int note = t->note[i];
        t->note[i] = -1;
        if (note >= 0 && heldBy(t, note) == 0)
            out[n++] = (KeysEvent){(uint8_t)note, false};
    }
    t->count = 0;
    return n;
}

int keysUpdate(KeysTracker *t, const KeysLayout *k, const LiveFinger *fingers, int count, KeysEvent *out)
{
    int n = 0;
    uint64_t packed = keysPack(k);
    if (packed != t->layout) {
        n = releaseAll(t, out);
        t->layout = packed;
    }
    count = count < 0 ? 0 : count > LIVE_FINGERS ? LIVE_FINGERS : count;
    KeysTracker before = *t;
    int ons[LIVE_FINGERS], on_count = 0;
    t->count = count;
    for (int i = 0; i < count; i++) {
        int was = find(&before, fingers[i].id), note = keysNoteAt(k, fingers[i].x, fingers[i].y);
        int old = was >= 0 ? before.note[was] : -1;
        // The Pads don't slide: a finger keeps the pad it hit till it lifts.
        if (was >= 0 && (k->kind == KEYS_DRUMS || note == old))
            note = old;
        else if (was >= 0 && note < 0 && old >= 0)
            note = -1;  // Off the keys: it lets go.
        t->id[i] = fingers[i].id;
        t->note[i] = note;
        bool told = false;  // Two fingers coming down on one note at once: one note.
        for (int j = 0; j < on_count; j++)
            told |= ons[j] == note;
        if (note >= 0 && note != old && !told)
            ons[on_count++] = note;
    }
    for (int i = 0; i < before.count; i++) {  // Offs first, once per note no finger holds now.
        int note = before.note[i];
        bool told = false;
        for (int j = 0; j < i; j++)
            told |= before.note[j] == note;
        if (note >= 0 && !told && heldBy(t, note) == 0)
            out[n++] = (KeysEvent){(uint8_t)note, false};
    }
    for (int i = 0; i < on_count; i++)
        out[n++] = (KeysEvent){(uint8_t)ons[i], true};
    return n;
}

void keysHeld(const KeysTracker *t, uint64_t held[2])
{
    held[0] = held[1] = 0;
    for (int i = 0; i < t->count; i++)
        if (t->note[i] >= 0 && t->note[i] < 128)
            held[t->note[i] >> 6] |= 1ull << (t->note[i] & 63);
}

uint64_t keysPack(const KeysLayout *k)
{
    uint64_t v = (uint64_t)(k->kind & 3) | (uint64_t)(k->octave & 15) << 2;
    const int fields[4] = {k->x, k->y, k->w, k->h};
    for (int i = 0; i < 4; i++)
        v |= (uint64_t)((uint32_t)(fields[i] < 0 ? 0 : fields[i]) & FIELD_MASK) << (6 + 12 * i);
    return v;
}

void keysUnpack(uint64_t packed, KeysLayout *k)
{
    k->kind = (KeysKind)(packed & 3);
    k->octave = (int)(packed >> 2 & 15);
    int *fields[4] = {&k->x, &k->y, &k->w, &k->h};
    for (int i = 0; i < 4; i++)
        *fields[i] = (int)(packed >> (6 + 12 * i) & FIELD_MASK);
}
