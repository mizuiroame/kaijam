// Made-up sounds for the tuner's tests: plucked strings, voices, noise, and a
// stand-in for the console's microphone, after what mictest measured: a
// steady sound is erased after a while, the lowest notes come in weak, and
// the quiet is at -75 dB.
#pragma once

#include <stdbool.h>

#define SIGNAL_RATE 48000

// -1 to 1, the same sequence each run.
float signalNoise(void);
// Adds a plucked string at hz to out from sample start on (count in all).
// Its overtones are a little sharp (stiffness), die sooner the higher they
// are, and it starts sharp_cents sharp.
void signalPluck(float *out, int count, int start, double hz, double level, double sharp_cents);
// Adds noise.
void signalAddNoise(float *out, int count, double level_db);

// The microphone: gain control, an overtone-friendly low cut at cut_hz, and a
// suppressor that takes each band's steady part away after about hold_s.
typedef struct {
    double cut_hz;
    double hold_s;
    double noise_db;
    int chatter;    // The suppressor opens and closes in groups of bands, and the gain follows slowly.
    unsigned seed;  // Of the chatter.
} MicModel;
void signalThroughMic(float *x, int count, const MicModel *mic);
