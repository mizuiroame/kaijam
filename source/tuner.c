// SPDX-License-Identifier: MIT
#include "tuner.h"

#include <math.h>
#include <string.h>

#define LOW_PASS_HZ 2600.0
#define LOW_PASS_Q1 0.5412  // Two of them, a fourth-order Butterworth's.
#define LOW_PASS_Q2 1.3066
#define BEHIND_MAX (MIC_RING - PITCH_WINDOW - 8 * PLUCK_HOP)  // Further behind than this: some is skipped.

void tunerInit(Tuner *t)
{
    memset(t->window, 0, sizeof(t->window));
    memset(&t->work, 0, sizeof(t->work));
    pluckReset(&t->pluck);
    t->next = PITCH_WINDOW;
    t->target = 0;
    atomic_store(&t->target_hz, 0.0f);
    atomic_store(&t->lowest_hz, 0.0f);
    spscInit(&t->readings, t->items, sizeof(TunerReading), TUNER_READINGS);
}

void tunerSetTarget(Tuner *t, float hz)
{
    atomic_store_explicit(&t->target_hz, hz, memory_order_relaxed);
}

void tunerSetLowest(Tuner *t, float hz)
{
    atomic_store_explicit(&t->lowest_hz, hz, memory_order_relaxed);
}

bool tunerNext(Tuner *t, TunerReading *out)
{
    return spscPop(&t->readings, out);
}

// A second-order low pass (Butterworth's, in the usual bilinear form), over
// the window in place. It starts as if the first sample had always been there.
static void lowPass(float *x, int count, double q)
{
    double w = 2 * M_PI * LOW_PASS_HZ / PITCH_RATE, alpha = sin(w) / (2 * q), a0 = 1 + alpha;
    double b0 = (1 - cos(w)) / 2 / a0, a1 = -2 * cos(w) / a0, a2 = (1 - alpha) / a0;
    double x1 = x[0], x2 = x[0], y1 = x[0], y2 = x[0];
    for (int i = 0; i < count; i++) {
        double y = b0 * (x[i] + 2 * x1 + x2) - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x[i];
        y2 = y1;
        y1 = y;
        x[i] = (float)y;
    }
}

static float toDb(double power)
{
    return power > 1e-12 ? (float)(10 * log10(power)) : -120.0f;
}

static double meanPower(const float *x, int count)
{
    double power = 0;
    for (int i = 0; i < count; i++)
        power += (double)x[i] * x[i];
    return power / count;
}

static void readHop(Tuner *t)
{
    double whole = meanPower(t->window + PITCH_WINDOW - PLUCK_HOP, PLUCK_HOP);
    // Most of the microphone's noise is over the notes: without it, fainter ones are read.
    lowPass(t->window, PITCH_WINDOW, LOW_PASS_Q1);
    lowPass(t->window, PITCH_WINDOW, LOW_PASS_Q2);
    float target = atomic_load_explicit(&t->target_hz, memory_order_relaxed);
    if (target != t->target)
        pluckReset(&t->pluck);  // Another string: what was read isn't about it.
    t->target = target;
    float level = pluckLevel(t->window + PITCH_WINDOW - PLUCK_HOP, PLUCK_HOP);
    float high = toDb(whole - meanPower(t->window + PITCH_WINDOW - PLUCK_HOP, PLUCK_HOP));
    Pitch p = {0};
    if (pluckNeedsPitch(&t->pluck, level))
        p = target > 0 ? pitchDetectNear(&t->work, t->window, target, TUNER_REACH_CENTS)
                       : pitchDetectAbove(&t->work, t->window, atomic_load_explicit(&t->lowest_hz, memory_order_relaxed));
    pluckFeed(&t->pluck, level, high, &p);
    TunerReading r = {t->pluck.state, t->pluck.hz, t->pluck.spread, level, t->pluck.by_overtones, target};
    spscPush(&t->readings, &r);  // Full: nobody is looking.
}

int tunerStep(Tuner *t, const MicRing *ring)
{
    int hops = 0;
    uint64_t written = micRingWritten(ring);
    if (written > t->next + BEHIND_MAX)
        t->next = written;
    while (t->next <= written) {
        if (!micRingRead(ring, t->next, t->window, PITCH_WINDOW)) {
            t->next = micRingWritten(ring);  // Written over: from the newest on.
            break;
        }
        readHop(t);
        t->next += PLUCK_HOP;
        hops++;
    }
    return hops;
}
