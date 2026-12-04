// The Pads' two kits as WAV files, to hear on the PC before the console:
//   make -C tests kits KITS=<folder>
// Writes <folder>/<kit>/NN <pad>.wav for each of the 16 pads, <folder>/<kit> groove.wav
// (a bar pattern played twice, then every pad in turn), and prints how long a
// 10 ms buffer of drums takes here.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "gm.h"
#include "keys.h"

#define MOST_SECONDS 4
#define GROOVE_BPM 100
#define BUFFER 480

static const char *const PAD_NAMES[KEYS_PADS] = {
    "Crash", "Ride", "Hi-hat", "Open hi-hat", "High tom", "Middle tom", "Low tom", "Cowbell",
    "Snare", "Rim", "Clap", "Tambourine", "Kick", "High conga", "Low conga", "Maracas"};

static int16_t g_out[MOST_SECONDS * 12 * GM_RATE];

static void put16(FILE *f, unsigned v)
{
    fputc(v & 0xFF, f);
    fputc(v >> 8 & 0xFF, f);
}

static void put32(FILE *f, unsigned v)
{
    put16(f, v & 0xFFFF);
    put16(f, v >> 16);
}

static void writeWav(const char *path, const int16_t *x, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fwrite("RIFF", 1, 4, f);
    put32(f, 36 + 2 * (unsigned)n);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 1);
    put32(f, GM_RATE);
    put32(f, GM_RATE * 2);
    put16(f, 2);
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, 2 * (unsigned)n);
    fwrite(x, 2, (size_t)n, f);
    fclose(f);
}

static int16_t sample(float x)
{
    x *= 2.0f;  // About the engine's instruments' volume.
    x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
    return (int16_t)lrintf(x * 32767.0f);
}

static void setKit(GmSynth *s, bool electronic)
{
    gmReset(s);
    s->channels[GM_CH_PADS].program = electronic ? GM_KIT_ELECTRONIC : 0;  // As the engine sets it.
}

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static volatile float g_sink;

static void renderPad(bool electronic, int pad, const char *folder)
{
    static GmSynth s;
    setKit(&s, electronic);
    KeysLayout k = {.kind = KEYS_DRUMS};
    int note = keysNote(&k, pad), n = 0;
    gmNoteOn(&s, GM_CH_PADS, note, 110);
    while (n < MOST_SECONDS * GM_RATE && gmVoicesOn(&s) > 0)
        g_out[n++] = sample(gmNext(&s));
    float peak = 0, sum = 0;
    for (int i = 0; i < n; i++) {
        peak = fmaxf(peak, fabsf(g_out[i] / 32767.0f));
        sum += (g_out[i] / 32767.0f) * (g_out[i] / 32767.0f);
    }
    double start = seconds();  // The same again, timed: one voice's cost per sample.
    for (int r = 0; r < 20; r++) {
        gmNoteOn(&s, GM_CH_PADS, note, 110);
        for (int i = 0; i < n; i++)
            g_sink += gmNext(&s);
    }
    double ns = (seconds() - start) * 1e9 / (20.0 * (n ? n : 1));
    char path[512];
    snprintf(path, sizeof(path), "%s/%02d %s.wav", folder, pad + 1, PAD_NAMES[pad]);
    writeWav(path, g_out, n);
    printf("  %-12s note %2d  %5.2f s  peak %.2f  rms %.3f  %4.0f ns a sample\n", PAD_NAMES[pad], note,
           (double)n / GM_RATE, (double)peak, sqrt((double)sum / (n ? n : 1)), ns);
}

// Two bars of a rock beat with eighth hi-hats, then each pad once.
static int renderGroove(bool electronic)
{
    static GmSynth s;
    setKit(&s, electronic);
    int eighth = GM_RATE * 60 / GROOVE_BPM / 2, n = 0;
    for (int bar = 0; bar < 4; bar++)
        for (int e = 0; e < 8; e++) {
            gmNoteOn(&s, GM_CH_PADS, bar == 3 && e == 7 ? 46 : 42, e % 2 ? 70 : 100);
            if (e == 0 || e == 5)
                gmNoteOn(&s, GM_CH_PADS, 36, 120);
            if (e == 2 || e == 6)
                gmNoteOn(&s, GM_CH_PADS, bar == 1 ? 39 : 38, 115);
            if (bar == 0 && e == 0)
                gmNoteOn(&s, GM_CH_PADS, 49, 110);
            if (bar == 2 && e % 2 == 0)
                gmNoteOn(&s, GM_CH_PADS, 51, 90);
            for (int i = 0; i < eighth; i++)
                g_out[n++] = sample(gmNext(&s));
        }
    KeysLayout k = {.kind = KEYS_DRUMS};
    for (int pad = 0; pad < KEYS_PADS; pad++) {
        gmNoteOn(&s, GM_CH_PADS, keysNote(&k, pad), 110);
        for (int i = 0; i < 2 * eighth; i++)
            g_out[n++] = sample(gmNext(&s));
    }
    for (int i = 0; i < GM_RATE * 2 && n < (int)(sizeof(g_out) / sizeof(g_out[0])); i++)
        g_out[n++] = sample(gmNext(&s));
    return n;
}

// Each buffer, struck again: a voice for each of these at once.
static double costOf(bool electronic, const int *notes, int count)
{
    static GmSynth s;
    setKit(&s, electronic);
    volatile float sink = 0;
    double start = seconds();
    for (int b = 0; b < 1000; b++) {
        if (b % 20 == 0)
            for (int i = 0; i < count; i++)
                gmNoteOn(&s, GM_CH_PADS, notes[i], 100);
        for (int i = 0; i < BUFFER; i++)
            sink += gmNext(&s);
    }
    (void)sink;
    return (seconds() - start) * 1e6 / 1000;
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "kits";
    gmInit();
    mkdir(out, 0755);
    for (int kit = 0; kit < 2; kit++) {
        const char *name = kit ? "Electronic" : "Acoustic";
        char folder[400];
        snprintf(folder, sizeof(folder), "%s/%s", out, name);
        mkdir(folder, 0755);
        printf("%s\n", name);
        for (int pad = 0; pad < KEYS_PADS; pad++)
            renderPad(kit, pad, folder);
        char path[512];
        snprintf(path, sizeof(path), "%s/%s groove.wav", out, name);
        writeWav(path, g_out, renderGroove(kit));
    }
    static const int CYMBALS[16] = {49, 51, 46, 57, 49, 51, 46, 57, 49, 51, 46, 57, 49, 51, 46, 57};
    static const int PADS[16] = {49, 51, 42, 46, 50, 47, 45, 56, 38, 37, 39, 54, 36, 62, 64, 70};
    int every[47];  // Every drum of the kit at once: the most there can be.
    for (int i = 0; i < 47; i++)
        every[i] = 35 + i;
    for (int kit = 0; kit < 2; kit++)
        printf("%s: a 10 ms buffer with 16 cymbals struck: %.0f us; all 16 pads: %.0f us; all 47 drums: %.0f us\n",
               kit ? "Electronic" : "Acoustic", costOf(kit, CYMBALS, 16), costOf(kit, PADS, 16),
               costOf(kit, every, 47));
    return 0;
}
