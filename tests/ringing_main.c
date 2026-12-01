// The table of make ringing.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ringing.h"
#include "tuning.h"

static const int INSTRUMENTS[] = {INSTRUMENT_GUITAR, INSTRUMENT_BASS, INSTRUMENT_UKULELE};

static RingString stringOf(int note, int n)
{
    static const double OFF[] = {0, -23, 14, 31};
    double hz = tuningHz(note, 440, 0) * pow(2, OFF[n % 4] / 1200);
    return (RingString){.hz = hz, .level = 0.06 + 0.1 * (n % 3), .stiff = 0.00005 + 0.00004 * (n % 4), .life = 1.2 + 0.5 * (n % 5),
                        .beat_hz = 0.25 + 0.35 * (n % 4), .sharp = 5 + 4 * (n % 4), .where = 0.13 + 0.05 * (n % 4), .seed = n};
}

static void held(int mic, bool chosen)
{
    RingCount all = {0};
    int strings = 0, missed = 0, clean = 0, n = 0;
    double first = 0;
    for (int i = 0; i < 3; i++) {
        Tuning t = instrumentTuning(INSTRUMENTS[i], NULL);
        for (int s = 0; s < t.count * 2; s++, n++) {
            int note = t.notes[s % t.count], frames;
            RingString r = stringOf(note, n);
            ringClear();
            ringPluck(&r, 0.5, 9);
            ringThroughMic(mic, (unsigned)n + 1);
            ringListen(chosen ? tuningHz(note, 440, 0) : 0, &frames);
            RingCount c = ringCount(r.hz, 0.5, RING_SECONDS);
            strings++;
            missed += c.first_s < 0;
            clean += c.first_s >= 0 && !c.notes && !c.wrong && !c.jumps && !c.dropouts;
            first = fmax(first, c.first_s);
            all.frames += c.frames, all.notes += c.notes, all.wrong += c.wrong, all.octaves += c.octaves;
            all.jumps += c.jumps, all.dropouts += c.dropouts, all.blank += c.blank, all.flickers += c.flickers;
            all.biggest = fmax(all.biggest, c.biggest), all.sum += c.sum, all.worst = fmax(all.worst, c.worst);
        }
    }
    printf("mic %d %-6s %d strings (%d missed, %2d without a flaw), first in %.2f s | notes %3d, wrong frames %4d (octaves %3d), "
           "jumps>3c %3d (most %4.1f), drop-outs %2d, flickers %3d | %.2f c/s moved, worst off %4.1f\n",
           mic, chosen ? "chosen" : "any", strings, missed, clean, first, all.notes, all.wrong, all.octaves, all.jumps, all.biggest,
           all.dropouts, all.flickers, all.sum / (all.frames * (double)PLUCK_HOP / PITCH_RATE + 1e-9), all.worst);
}

static int compareTimes(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

// Another string over one that rings; the same one again, retuned; a peg turned while it rings.
static void follows(int mic, const char *what, int kind)
{
    double times[18];
    int never = 0, count = 0;
    for (int n = 0; n < 18; n++) {
        Tuning t = instrumentTuning(INSTRUMENTS[n % 3], NULL);
        int note = t.notes[n / 3 % t.count], other = t.notes[(n / 3 + 1) % t.count], frames;
        RingString a = stringOf(note, n), b = stringOf(other, n + 1);
        double at = 2.0, right = b.hz;
        if (kind == 4 || kind == 5) {  // A string that is an overtone of the first (B3 or E4 over E2, E4 over A2).
            static const int PAIRS[3][2] = {{40, 59}, {40, 64}, {45, 64}};
            a = stringOf(PAIRS[n % 3][0], n);
            b = stringOf(PAIRS[n % 3][1], n + 1);
            right = b.hz;
        }
        if (kind == 1 || kind == 2) {
            b = a;
            b.hz *= pow(2, 25 / 1200.0);
            b.level *= kind == 2 ? 0.4 : 1;
            right = b.hz;
        }
        ringClear();
        if (kind == 3) {
            a.turn_s = 0.7;
            a.turn_cents = n % 2 ? 30 : -30;
            a.life += 1.5;
            at = 0.5 + a.turn_s + RING_TURN_S;
            right = a.hz * pow(2, a.turn_cents / 1200);
            ringPluck(&a, 0.5, 9);
        } else {
            ringPluck(&a, 0.5, kind == 0 || kind == 5 ? 9 : 2.0);
            ringPluck(&b, 2.0, 9);
        }
        ringThroughMic(mic, (unsigned)n + 1);
        ringListen(0, &frames);
        double s = ringReached(right, at, kind == 3 ? 8 : 12);
        never += s < 0;
        times[count++] = s < 0 ? 99 : s;
    }
    qsort(times, (size_t)count, sizeof(times[0]), compareTimes);
    printf("mic %d %-34s followed: median %.2f s, three quarters within %.2f, never %d of %d\n", mic, what, times[count / 2],
           times[count * 3 / 4], never, count);
}

// One microphone (0 to 3).
int main(int argc, char **argv)
{
    int mic = argc > 1 ? atoi(argv[1]) % RING_MICS : 0;
    for (int chosen = 0; chosen < 2; chosen++)
        held(mic, chosen);
    follows(mic, "another string, the first rings on", 0);
    follows(mic, "the same again, 25 cents up", 1);
    follows(mic, "the same, 25 cents up, softer", 2);
    follows(mic, "an overtone's string, first damped", 4);
    follows(mic, "an overtone's string, first rings on", 5);
    follows(mic, "a peg turned 30 cents as it rings", 3);
    return 0;
}
