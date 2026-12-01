#include "signals.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FFT 1024
#define STEP 256
#define PARTIALS 30
#define STIFFNESS 0.00003

static unsigned g_seed = 12345;

float signalNoise(void)
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return (float)(g_seed >> 8) / 8388608.0f - 1.0f;
}

void signalAddNoise(float *out, int count, double level_db)
{
    float level = (float)(pow(10, level_db / 20) * sqrt(3));  // Uniform noise's root mean square is 1/sqrt(3).
    for (int i = 0; i < count; i++)
        out[i] += level * signalNoise();
}

void signalPluck(float *out, int count, int start, double hz, double level, double sharp_cents)
{
    double stretch = sqrt(1 + STIFFNESS);  // So that the first partial is at hz.
    for (int h = 1; h <= PARTIALS; h++) {
        double f = hz * h * sqrt(1 + STIFFNESS * h * h) / stretch;
        if (f > SIGNAL_RATE / 2.5)
            break;
        double loud = level * fabs(sin(M_PI * h * 0.21)) / h, phase = h * 1.3;
        double life = 2.2 / (1 + 0.25 * (h - 1)) * pow(110 / hz, 0.3);  // Seconds.
        for (int i = start; i < count; i++) {
            double t = (double)(i - start) / SIGNAL_RATE;
            double attack = t < 0.003 ? t / 0.003 : 1;
            double bent = f * pow(2, sharp_cents * exp(-t / 0.15) / 1200);
            phase += 2 * M_PI * bent / SIGNAL_RATE;
            out[i] += (float)(loud * attack * exp(-t / life) * sin(phase));
        }
    }
}

// An in-place FFT (inverse if sign is 1), n a power of two.
static void fft(double *re, double *im, int n, int sign)
{
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            double t = re[i];
            re[i] = re[j], re[j] = t;
            t = im[i];
            im[i] = im[j], im[j] = t;
        }
    }
    for (int len = 2; len <= n; len <<= 1)
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < len / 2; k++) {
                double a = sign * 2 * M_PI * k / len, wr = cos(a), wi = sin(a);
                int p = i + k, q = i + k + len / 2;
                double tr = re[q] * wr - im[q] * wi, ti = re[q] * wi + im[q] * wr;
                re[q] = re[p] - tr, im[q] = im[p] - ti;
                re[p] += tr, im[p] += ti;
            }
}

static void lowCut(float *x, int count, double hz)
{
    double a = exp(-2 * M_PI * hz / SIGNAL_RATE);
    for (int pass = 0; pass < 3; pass++) {
        double low = 0;
        for (int i = 0; i < count; i++) {
            low = low * a + x[i] * (1 - a);
            x[i] -= (float)low;
        }
    }
}

// Loud sounds are brought toward -14 dB.
static void gainControl(float *x, int count)
{
    double power = 0;
    for (int i = 0; i < count; i++) {
        power += (x[i] * x[i] - power) * 0.0005;
        double level = sqrt(power);
        if (level > 0.2)
            x[i] *= (float)(0.2 / level);
    }
}

// Each band's steady part is learned (hold_s) and taken away.
static void suppress(float *x, int count, double hold_s)
{
    static double re[FFT], im[FFT], steady[FFT];
    float *out = calloc((size_t)count + FFT, sizeof(float));
    memset(steady, 0, sizeof(steady));
    double learn = STEP / (hold_s * SIGNAL_RATE);
    for (int at = 0; at + FFT <= count; at += STEP) {
        for (int i = 0; i < FFT; i++) {
            re[i] = x[at + i] * (0.5 - 0.5 * cos(2 * M_PI * i / FFT));
            im[i] = 0;
        }
        fft(re, im, FFT, -1);
        for (int k = 0; k < FFT; k++) {
            double power = re[k] * re[k] + im[k] * im[k];
            steady[k] += (power - steady[k]) * (power < steady[k] ? 0.2 : learn);
            double keep = power > 0 ? 1 - 1.6 * steady[k] / power : 0;
            keep = keep < 0.001 ? 0.001 : keep;
            re[k] *= keep;
            im[k] *= keep;
        }
        fft(re, im, FFT, 1);
        for (int i = 0; i < FFT; i++)
            out[at + i] += (float)(re[i] / FFT * (0.5 - 0.5 * cos(2 * M_PI * i / FFT)) / 1.5);
    }
    memcpy(x, out, (size_t)count * sizeof(float));
    free(out);
}

// Groups of bands go quiet (by 30 dB) and come back, each at its own times,
// more often the fainter the sound is, as a suppressor unsure of it does.
#define GROUPS 6
static void chatter(float *x, int count, unsigned seed)
{
    static double re[FFT], im[FFT];
    double gain[GROUPS], goal[GROUPS];
    int left[GROUPS];
    float *out = calloc((size_t)count + FFT, sizeof(float));
    unsigned r = seed * 2654435761u + 7;
    for (int g = 0; g < GROUPS; g++)
        gain[g] = goal[g] = 1, left[g] = 60 + g * 17;
    for (int at = 0; at + FFT <= count; at += STEP) {
        double power = 0;
        for (int i = 0; i < FFT; i++) {
            re[i] = x[at + i] * (0.5 - 0.5 * cos(2 * M_PI * i / FFT));
            im[i] = 0;
            power += x[at + i] * x[at + i];
        }
        bool faint = power / FFT < 0.0009;
        fft(re, im, FFT, -1);
        for (int g = 0; g < GROUPS; g++) {
            if (--left[g] <= 0) {
                r = r * 1664525u + 1013904223u;
                goal[g] = goal[g] < 1 ? 1 : 0.03;
                left[g] = (int)((goal[g] < 1 ? 15 : faint ? 20 : 70) + (r >> 16) % (faint ? 40 : 90));
            }
            gain[g] += (goal[g] - gain[g]) * 0.4;
        }
        for (int k = 0; k < FFT; k++) {
            int bin = k <= FFT / 2 ? k : FFT - k, g = bin < 3 ? 0 : bin < 6 ? 1 : bin < 10 ? 2 : bin < 18 ? 3 : bin < 40 ? 4 : 5;
            re[k] *= gain[g];
            im[k] *= gain[g];
        }
        fft(re, im, FFT, 1);
        for (int i = 0; i < FFT; i++)
            out[at + i] += (float)(re[i] / FFT * (0.5 - 0.5 * cos(2 * M_PI * i / FFT)) / 1.5);
    }
    memcpy(x, out, (size_t)count * sizeof(float));
    free(out);
}

// Faint sounds are raised slowly, by up to 20 dB, and loud ones lowered at once.
static void slowGain(float *x, int count)
{
    double level = 0, gain = 1;
    for (int i = 0; i < count; i++) {
        double v = fabs(x[i]);
        level += (v - level) * (v > level ? 0.01 : 0.00005);
        double want = level > 0.0004 ? 0.12 / level : 1;
        want = want > 10 ? 10 : want;
        gain += (want - gain) * (want < gain ? 0.002 : 0.00003);
        x[i] *= (float)gain;
    }
}

void signalThroughMic(float *x, int count, const MicModel *mic)
{
    if (mic->cut_hz > 0)
        lowCut(x, count, mic->cut_hz);
    gainControl(x, count);
    if (mic->hold_s > 0)
        suppress(x, count, mic->hold_s);
    if (mic->chatter) {
        chatter(x, count, mic->seed);
        slowGain(x, count);
    }
    signalAddNoise(x, count, mic->noise_db);
    for (int i = 0; i < count; i++) {
        float v = roundf(x[i] * 32768);
        x[i] = (v > 32767 ? 32767 : v < -32768 ? -32768 : v) / 32768;
    }
}
