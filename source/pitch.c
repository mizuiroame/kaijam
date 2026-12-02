// SPDX-License-Identifier: MIT
// After P. McLeod and G. Wyvill, "A smarter way to find pitch" (2005).
#include "pitch.h"

#include <math.h>
#include <string.h>

#define LAG_MAX PITCH_LAG_MAX
#define LAG_MIN (PITCH_RATE / PITCH_MAX_HZ)
#define SUM (PITCH_WINDOW - LAG_MAX)  // Samples in each sum, the same for every lag.
#define PEAK_RATIO 0.93f              // The first peak this near the highest is the period.
#define CLARITY_MIN 0.80f
#define NEAR_CLARITY_MIN 0.70f        // A string's note, known to be there, may be less clear;
#define NEAR_RATIO 0.85f              // but not much less than the clearest there is.
#define OVERTONES_RATIO 0.80f         // A period this much shorter than the string's is an overtone's.
#define QUIET 2e-8f                   // Mean power under this (-77 dB) is silence;
#define NEAR_QUIET 1e-8f              // for a string's note, -80 dB.

typedef float Four __attribute__((vector_size(16)));

// The sum of a[i] * b[i] over SUM samples, sixteen at a time.
static float dot(const float *a, const float *b)
{
    Four sums[4] = {{0}};
    int i = 0;
    for (; i + 16 <= SUM; i += 16) {
        Four p[4], q[4];
        memcpy(p, a + i, sizeof(p));
        memcpy(q, b + i, sizeof(q));
        for (int k = 0; k < 4; k++)
            sums[k] += p[k] * q[k];
    }
    Four all = sums[0] + sums[1] + sums[2] + sums[3];
    float sum = all[0] + all[1] + all[2] + all[3];
    for (; i < SUM; i++)
        sum += a[i] * b[i];
    return sum;
}

static void fillNsdf(PitchWork *w)
{
    const float *x = w->x;
    double power_a = dot(x, x), power_b = power_a;
    for (int lag = 0; lag <= LAG_MAX; lag++) {
        float r = dot(x, x + lag);
        double power = power_a + power_b;
        w->nsdf[lag] = power > 0 ? (float)(2.0 * r / power) : 0;
        if (lag < LAG_MAX)
            power_b += (double)x[lag + SUM] * x[lag + SUM] - (double)x[lag] * x[lag];
    }
}

// The next hump before lag last: the highest point of the next stretch above
// zero from *at on, and *at moved past it. 0 if there are no more.
static int nextHumpBefore(const float *nsdf, int *at, int last)
{
    int i = *at, best = 0;
    while (i < last && !best) {
        while (i < last && nsdf[i] <= 0)
            i++;
        for (; i < last && nsdf[i] > 0; i++)
            if (i >= LAG_MIN && nsdf[i] > nsdf[i - 1] && nsdf[i] >= nsdf[i + 1] && (!best || nsdf[i] > nsdf[best]))
                best = i;
    }
    *at = i;
    return best;
}

static int nextHump(const float *nsdf, int *at)
{
    return nextHumpBefore(nsdf, at, LAG_MAX);
}

// Past the first stretch, around lag 0, which is always a peak.
static int humpsStart(const float *nsdf)
{
    int i = 1;
    while (i < LAG_MAX && nsdf[i] > 0)
        i++;
    return i;
}

// The tone's period, not longer than last: the first hump near the highest of all. 0 if none is.
static int findPeriod(const float *nsdf, float clarity_min, int last, float *highest)
{
    *highest = 0;
    int start = humpsStart(nsdf), lag;
    for (int at = start; (lag = nextHumpBefore(nsdf, &at, last)) != 0;)
        *highest = fmaxf(*highest, nsdf[lag]);
    if (*highest < clarity_min)
        return 0;
    for (int at = start; (lag = nextHumpBefore(nsdf, &at, last)) != 0;)
        if (nsdf[lag] >= *highest * PEAK_RATIO)
            return lag;
    return 0;
}

// The hump that's nearest to target_hz of those about as high, within reach cents. 0 if none is.
static int findNear(const float *nsdf, float target_hz, float reach, float highest)
{
    float best = 0, distance = reach;
    int lag, found = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int at = humpsStart(nsdf); (lag = nextHump(nsdf, &at)) != 0;) {
            float cents = fabsf(1200.0f * log2f(PITCH_RATE / (float)lag / target_hz));
            if (cents > reach || nsdf[lag] < NEAR_CLARITY_MIN || nsdf[lag] < highest * NEAR_RATIO)
                continue;
            if (pass == 0) {
                best = fmaxf(best, nsdf[lag]);
            } else if (nsdf[lag] >= best * PEAK_RATIO && cents <= distance) {
                found = lag;
                distance = cents;
            }
        }
    return found;
}

// How far from lag the peak is: a parabola fitted to the points around it
// (more of them for long periods, so noise counts less), k to each side.
static float peakShift(const float *nsdf, int lag, int k)
{
    k = k < 1 ? 1 : lag + k > LAG_MAX ? LAG_MAX - lag : k;
    double n = 2 * k + 1, j2 = 0, j4 = 0, y = 0, jy = 0, j2y = 0;
    for (int j = -k; j <= k; j++) {
        double sq = (double)j * j, v = nsdf[lag + j];
        j2 += sq;
        j4 += sq * sq;
        y += v;
        jy += j * v;
        j2y += sq * v;
    }
    double bend = (n * j2y - j2 * y) / (n * j4 - j2 * j2);
    double shift = bend < 0 ? -(jy / j2) / (2 * bend) : 0;
    return shift > k ? (float)k : shift < -k ? (float)-k : (float)shift;
}

// The samples without their mean, into w->x. False if they're silence.
static bool prepare(PitchWork *w, const float *samples, float quiet)
{
    float mean = 0, power = 0;
    for (int i = 0; i < PITCH_WINDOW; i++)
        mean += samples[i];
    mean /= PITCH_WINDOW;
    for (int i = 0; i < PITCH_WINDOW; i++) {
        w->x[i] = samples[i] - mean;
        power += w->x[i] * w->x[i];
    }
    return power / PITCH_WINDOW > quiet;  // Not if it isn't a number.
}

static Pitch pitchAt(const PitchWork *w, int lag, int detail_lag)
{
    float b = w->nsdf[lag];
    Pitch p = {.hz = PITCH_RATE / ((float)lag + peakShift(w->nsdf, lag, detail_lag / 16)), .clarity = b > 1 ? 1 : b};
    return p;
}

Pitch pitchDetect(PitchWork *w, const float *samples)
{
    return pitchDetectAbove(w, samples, PITCH_MIN_HZ);
}

Pitch pitchDetectAbove(PitchWork *w, const float *samples, float lowest_hz)
{
    Pitch none = {0};
    if (!prepare(w, samples, QUIET))
        return none;
    fillNsdf(w);
    float highest;
    int last = lowest_hz > PITCH_MIN_HZ ? (int)ceilf(PITCH_RATE / lowest_hz) : LAG_MAX;
    int lag = findPeriod(w->nsdf, CLARITY_MIN, last < LAG_MAX ? last : LAG_MAX, &highest);
    return lag ? pitchAt(w, lag, lag) : none;
}

Pitch pitchDetectNear(PitchWork *w, const float *samples, float target_hz, float reach)
{
    Pitch none = {0};
    if (!(target_hz > 0) || !prepare(w, samples, NEAR_QUIET))
        return none;
    fillNsdf(w);
    float highest;
    int period = findPeriod(w->nsdf, NEAR_CLARITY_MIN, LAG_MAX, &highest);
    int lag = period ? findNear(w->nsdf, target_hz, reach, highest) : 0;
    if (!lag)
        return none;
    Pitch p = pitchAt(w, lag, period < lag ? period : lag);
    p.overtones = (float)period < OVERTONES_RATIO * (float)lag;
    return p;
}
