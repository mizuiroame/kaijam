// A string that rings, as a real one does, through the made-up microphone,
// and what the tuner shows of it.
#pragma once

#include "pluck.h"

#define RING_SECONDS 5
#define RING_FRAMES 600
#define RING_MICS 4
#define RING_TURN_S 1.0  // A peg is turned in this long.

typedef struct {
    double hz, level;
    double stiff;       // Inharmonicity.
    double life;        // Seconds, of the first partial.
    double beat_hz;     // Its two ways of moving are about this far apart.
    double sharp;       // Cents, at the attack.
    double where;       // Along the string it's plucked.
    double seed;
    double turn_s, turn_cents;  // A peg turned from then on.
} RingString;

typedef struct {
    double s;
    float hz;  // 0: nothing shown.
    PluckState state;
} RingShown;

typedef struct {
    int frames, notes, wrong, octaves, jumps, dropouts, blank, flickers;
    double first_s, biggest, sum, worst;
} RingCount;

void ringClear(void);
void ringPluck(const RingString *s, double start_s, double stop_s);
void ringThroughMic(int mic, unsigned seed);
const RingShown *ringListen(double target, int *frames);
RingCount ringCount(double right, double from, double to);
double ringReached(double right, double after, double reach);
