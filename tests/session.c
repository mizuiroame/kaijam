// A minute of tuning a guitar in Auto, as people do: each string plucked two
// or three times, let ring or damped, and on to the next one, with picks and
// fingers. Which plucks were never shown? (make session)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "ringing.h"
#include "tuning.h"

#define PLUCKS_MAX 64
#define SHOWN_S 0.3  // Shown for this long, within reach, before the next pluck.
#define REACH_CENTS 15

typedef struct {
    double at, hz;
    int note;
} Plucked;

static unsigned g_seed;

static double randomUnit(void)
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return (g_seed >> 8) / 16777216.0;
}

// True if hz shows, within reach, for SHOWN_S between from and to.
static bool shown(const RingShown *f, int frames, double hz, double from, double to)
{
    double since = -1;
    for (int i = 0; i < frames; i++) {
        if (f[i].s < from || f[i].s > to)
            continue;
        bool near = f[i].hz > 0 && fabs(1200 * log2(f[i].hz / hz)) <= REACH_CENTS;
        since = near ? since < 0 ? f[i].s : since : -1;
        if (since >= 0 && f[i].s - since >= SHOWN_S)
            return true;
    }
    return false;
}

// One session: how many plucks it had, and which were missed, by string (0 is the 6th).
static int session(int mic, unsigned seed, int missed[6], int all[6])
{
    static const int NOTES[] = {40, 45, 50, 55, 59, 64};
    Plucked p[PLUCKS_MAX];
    int count = 0;
    g_seed = seed;
    ringClear();
    double t = 0.5;
    for (int round = 0; round < 2; round++)
        for (int k = 0; k < 6 && count < PLUCKS_MAX - 3; k++) {
            int s = round ? 5 - k : k, times = 2 + (randomUnit() < 0.5);
            double off = (randomUnit() - 0.5) * 40;  // Out of tune a little.
            for (int i = 0; i < times && t < RING_SECONDS - 4; i++, count++) {
                double ring = 1.2 + 2.0 * randomUnit(), hz = tuningHz(NOTES[s], 440, 0) * pow(2, off / 1200);
                RingString r = {.hz = hz, .level = 0.03 + 0.12 * randomUnit(), .stiff = 0.00005 + 0.00006 * randomUnit(),
                                .life = 1.2 + 2.0 * randomUnit(), .beat_hz = 0.2 + 0.8 * randomUnit(),
                                .sharp = 4 + 10 * randomUnit(), .where = 0.1 + 0.2 * randomUnit(), .seed = count + seed};
                bool damped = randomUnit() < 0.5, pick = randomUnit() < 0.6;
                ringPluck(&r, t, damped ? t + ring : RING_SECONDS);
                if (pick)
                    ringClick(t, r.level * (0.5 + 2 * randomUnit()));
                p[count] = (Plucked){t, hz, s};
                t += ring + (damped ? 0.2 + 0.6 * randomUnit() : 0);
                off *= 0.5;  // Tuned a little better each time.
            }
        }
    ringThroughMic(mic, seed);
    int frames;
    const RingShown *f = ringListen(0, &frames);
    int misses = 0;
    for (int i = 0; i < count; i++) {
        double to = i + 1 < count ? p[i + 1].at : RING_SECONDS;
        bool ok = shown(f, frames, p[i].hz, p[i].at, to);
        if (!ok && getenv("SESSION_SAY")) {  // What showed instead, every 0.1 s.
            printf("  %5.2f s string %d (%.1f Hz) after %d, %.2f s long:", p[i].at, 6 - p[i].note, p[i].hz,
                   i ? 6 - p[i - 1].note : 0, to - p[i].at);
            for (int k = 0; k < frames; k++)
                if (f[k].s >= p[i].at && f[k].s < to && k % 5 == 0)
                    printf(" %.0f%c", f[k].hz > 0 ? 1200 * log2(f[k].hz / p[i].hz) : 9999, "ilshu"[f[k].state]);
            printf("\n");
        }
        all[p[i].note]++;
        missed[p[i].note] += !ok;
        misses += !ok;
    }
    return count;
}

int main(int argc, char **argv)
{
    int mic = argc > 1 ? atoi(argv[1]) % RING_MICS : 0, sessions = argc > 2 ? atoi(argv[2]) : 6;
    if (argc <= 3 || atoi(argv[3]))  // As the app does: nothing far under the 6th string.
        ringSetLowest(tuningHz(40, 440, 0) * pow(2, -350 / 1200.0));
    int missed[6] = {0}, all[6] = {0}, plucks = 0;
    for (int n = 0; n < sessions; n++)
        plucks += session(mic, 1000u + (unsigned)n * 7919u, missed, all);
    printf("mic %d %s, %d sessions, %d plucks | missed by string, 6th to 1st:", mic, argc <= 3 || atoi(argv[3]) ? "lowest" : "any   ", sessions, plucks);
    int total = 0;
    for (int s = 0; s < 6; s++) {
        printf(" %d/%d", missed[s], all[s]);
        total += missed[s];
    }
    printf(" | all %d (%.0f%%)\n", total, 100.0 * total / plucks);
    return 0;
}
