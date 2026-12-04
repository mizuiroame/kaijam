// The drums (gm_drums.c, gm_sounds.c): the two kits sound different on every
// pad, cymbals and hi-hats keep to the high frequencies (nothing folded down
// as a low hiss), the metal squares are band-limited, and a drum struck again
// stops ringing from before.
#include <math.h>
#include <string.h>

#include "check.h"
#include "gm.h"
#include "gm_drums.h"
#include "keys.h"

#define WINDOW 2048
#define FRAMES 6
#define BANDS 10

static GmSynth g_drums;
static float g_x[WINDOW * FRAMES];

// Energy of x in each DFT bin (Hann window), added over frames.
static void spectrum(const float *x, int frames, double power[WINDOW / 2])
{
    memset(power, 0, sizeof(double) * WINDOW / 2);
    static float cosines[WINDOW], window[WINDOW];
    if (window[1] == 0)
        for (int i = 0; i < WINDOW; i++) {
            cosines[i] = (float)cos(2 * M_PI * i / WINDOW);
            window[i] = 0.5f - 0.5f * cosines[i];
        }
    for (int f = 0; f < frames; f++) {
        const float *frame = x + f * WINDOW;
        for (int k = 1; k < WINDOW / 2; k++) {
            double re = 0, im = 0;
            for (int i = 0, at = 0; i < WINDOW; i++, at = (at + k) & (WINDOW - 1)) {
                float v = frame[i] * window[i];
                re += v * cosines[at];
                im -= v * cosines[(at + WINDOW * 3 / 4) & (WINDOW - 1)];
            }
            power[k] += re * re + im * im;
        }
    }
}

static double binHz(int k)
{
    return (double)k * GM_RATE / WINDOW;
}

static double share(const double power[WINDOW / 2], double lo, double hi)
{
    double in = 0, all = 0;
    for (int k = 1; k < WINDOW / 2; k++) {
        all += power[k];
        in += binHz(k) >= lo && binHz(k) < hi ? power[k] : 0;
    }
    return all > 0 ? in / all : 0;
}

static void strike(bool electronic, int note)
{
    gmReset(&g_drums);
    g_drums.channels[GM_CH_PADS].program = electronic ? GM_KIT_ELECTRONIC : 0;
    gmNoteOn(&g_drums, GM_CH_PADS, note, 110);
    for (int i = 0; i < WINDOW * FRAMES; i++)
        g_x[i] = gmNext(&g_drums);
}

// Log energy in octave bands from 40 Hz, as a share of all of it.
static void bands(const double power[WINDOW / 2], double out[BANDS])
{
    double lo = 40;
    for (int b = 0; b < BANDS; b++, lo *= 2)
        out[b] = 10 * log10(share(power, lo, lo * 2) + 1e-9);
}

// Samples until the drum is silent.
static int ring(void)
{
    int n = 0;
    while (gmVoicesOn(&g_drums) > 0 && n < 10 * GM_RATE) {
        gmNext(&g_drums);
        n++;
    }
    return n + WINDOW * FRAMES;
}

// Every pad: another spectrum (3 dB apart on average, over the bands within
// 60 dB of the top, each counted up to 20 dB), or another length (1.5 times).
static void testKitsDiffer(void)
{
    static double power[WINDOW / 2];
    KeysLayout k = {.kind = KEYS_DRUMS};
    int different = 0;
    for (int pad = 0; pad < KEYS_PADS; pad++) {
        double a[BANDS], e[BANDS];
        int length[2];
        for (int kit = 0; kit < 2; kit++) {
            strike(kit, keysNote(&k, pad));
            spectrum(g_x, 3, power);
            bands(power, kit ? e : a);
            length[kit] = ring();
        }
        double apart = 0;
        int counted = 0;
        for (int b = 0; b < BANDS; b++)
            if (a[b] > -60 || e[b] > -60) {
                apart += fmin(fabs(a[b] - e[b]), 20.0);
                counted++;
            }
        apart /= counted ? counted : 1;
        double longer = (double)(length[0] > length[1] ? length[0] : length[1]) /
                        (double)(length[0] < length[1] ? length[0] : length[1]);
        bool ok = apart > 3.0 || longer >= 1.5;
        different += ok;
        if (!ok)
            printf("pad %d: the kits are %.1f dB apart, %.2f times as long\n", pad, apart, longer);
    }
    CHECK(different == KEYS_PADS);
}

// Hi-hats, cymbals and the tambourine: almost all above 2 kHz.
static void testCymbalsAreHigh(void)
{
    static const int NOTES[] = {42, 44, 46, 49, 51, 52, 55, 57, 59, 54};
    static double power[WINDOW / 2];
    int clean = 0, tried = 0;
    for (int kit = 0; kit < 2; kit++)
        for (size_t i = 0; i < sizeof(NOTES) / sizeof(NOTES[0]); i++, tried++) {
            strike(kit, NOTES[i]);
            spectrum(g_x, 2, power);
            double low = share(power, 0, 2000);
            clean += low < 0.05;
            if (low >= 0.05)
                printf("kit %d note %d: %.0f%% under 2 kHz\n", kit, NOTES[i], 100 * low);
        }
    CHECK(clean == tried);
}

// Two squares high up, with no filter to speak of: what isn't on their odd
// harmonics has folded back from over half the sample rate.
static void testSquaresBandLimited(void)
{
    GmDrum d = {.metal = 1.0f, .metal_s = 60.0f, .metal_hz = 2950, .metal_set = GM_METAL_COWBELL,
                .metal_band_hz = 6000, .metal_q = 0.15f, .metal_high_hz = 20, .level = 1.0f};
    static GmDrumVoice v;
    static double power[WINDOW / 2];
    gmDrumStart(&v, &d, 1);
    for (int i = 0; i < WINDOW * FRAMES; i++)
        g_x[i] = gmDrumNext(&v);
    spectrum(g_x, FRAMES, power);
    double on = 0, all = 0;
    const double partials[2] = {2950, 2950 * 1.4815};
    for (int k = 1; k < WINDOW / 2; k++) {
        all += power[k];
        for (int p = 0; p < 2; p++)
            for (int h = 1; partials[p] * h < GM_RATE / 2; h += 2)
                on += fabs(binHz(k) - partials[p] * h) < 3 * binHz(1) ? power[k] : 0;
    }
    double folded = 1 - on / all;
    printf("metal squares at 2950 Hz: %.2f%% folded back\n", 100 * folded);
    CHECK(folded < 0.02);
}

static void testStruckAgain(void)
{
    gmReset(&g_drums);
    for (int i = 0; i < 20; i++) {  // A crash struck 20 times in a second: one ringing, the rest stopping.
        gmNoteOn(&g_drums, GM_CH_PADS, 49, 100);
        for (int n = 0; n < GM_RATE / 20; n++)
            gmNext(&g_drums);
    }
    CHECK(gmVoicesOn(&g_drums) <= 2);
    gmNoteOn(&g_drums, GM_CH_PADS, 46, 100);
    gmNoteOn(&g_drums, GM_CH_PADS, 42, 100);  // The closed hi-hat stops the open one.
    for (int n = 0; n < GM_RATE / 5; n++)
        gmNext(&g_drums);
    bool open = false;
    for (int i = 0; i < GM_VOICES; i++)
        open |= g_drums.voices[i].type == GM_VOICE_DRUM && g_drums.voices[i].note == 46;
    CHECK(!open);
}

void testDrums(void)
{
    gmInit();
    testKitsDiffer();
    testCymbalsAreHigh();
    testSquaresBandLimited();
    testStruckAgain();
}
