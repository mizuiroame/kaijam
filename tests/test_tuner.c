// The tuner on made-up sounds: the tone detector, the plucked note, and both
// behind a stand-in for the console's microphone.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "ringing.h"
#include "signals.h"
#include "tuner.h"
#include "tuning.h"

static PitchWork g_work;
static float g_x[PITCH_WINDOW];

static double cents(double hz, double right)
{
    return hz > 0 ? 1200 * log2(hz / right) : 9999;
}

// A steady tone of harmonics, the first one missing or not, and noise.
static void tone(double hz, int harmonics, double first, double level, double noise_level)
{
    for (int i = 0; i < PITCH_WINDOW; i++) {
        double v = 0;
        for (int h = 1; h <= harmonics; h++)
            if (h * hz < PITCH_RATE / 2.2)
                v += (h == 1 ? first : 1.0 / h) * sin(2 * M_PI * hz * h * i / PITCH_RATE + h);
        g_x[i] = (float)(v * level + noise_level * signalNoise());
    }
}

void testPitch(void)
{
    double worst_clean = 0, worst_noisy[3] = {0};
    int octaves = 0;
    for (int midi = 28; midi <= 93; midi++) {  // E1 to A6, 13 cents sharp.
        double hz = 440.0 * pow(2, (midi - 69 + 0.13) / 12);
        for (int harmonics = 1; harmonics <= 8; harmonics += 7) {
            tone(hz, harmonics, 1, 0.2, 0);
            double off = fabs(cents(pitchDetect(&g_work, g_x).hz, hz));
            octaves += off > 600;
            worst_clean = fmax(worst_clean, off);
        }
        for (int s = 0; s < 3; s++) {  // Noise 20, 10 and 6 dB under it.
            tone(hz, 6, 1, 0.2, 0.2 * 0.87 * pow(10, -(double[]){20, 10, 6}[s] / 20) * sqrt(3));
            double off = fabs(cents(pitchDetect(&g_work, g_x).hz, hz));
            if (off < 9000)
                worst_noisy[s] = fmax(worst_noisy[s], off);
            octaves += off > 600 && off < 9000;
        }
    }
    printf("pitch: worst clean tone %.2f cents; noise 20 dB under %.2f, 10 dB %.2f, 6 dB %.2f; octave errors %d\n",
           worst_clean, worst_noisy[0], worst_noisy[1], worst_noisy[2], octaves);
    CHECK(worst_clean < 2 && worst_noisy[0] < 4 && worst_noisy[1] < 12 && octaves == 0);
    tone(110, 6, 0, 0.3, 0);  // Without its fundamental, as a phone's speaker.
    CHECK(fabs(cents(pitchDetect(&g_work, g_x).hz, 110)) < 2);
    memset(g_x, 0, sizeof(g_x));
    CHECK(pitchDetect(&g_work, g_x).hz == 0);
    for (int i = 0; i < PITCH_WINDOW; i++)
        g_x[i] = 0.2f;
    CHECK(pitchDetect(&g_work, g_x).hz == 0);
    for (int n = 0; n < 50; n++) {
        for (int i = 0; i < PITCH_WINDOW; i++)
            g_x[i] = 0.3f * signalNoise();
        CHECK(pitchDetect(&g_work, g_x).hz == 0 && pitchDetectNear(&g_work, g_x, 82.4f, 200).hz == 0);
    }
    g_x[100] = NAN;
    CHECK(pitchDetect(&g_work, g_x).hz == 0);
    // Only the 8th overtone, as the console's E2: far from any string by itself, near E2 when it's the one chosen.
    tone(660.62, 1, 1, 0.004, 0.0002);
    CHECK(fabs(cents(pitchDetect(&g_work, g_x).hz, 660.62)) < 2);
    Pitch p = pitchDetectNear(&g_work, g_x, 82.41f, 200);
    CHECK(fabs(cents(p.hz, 660.62 / 8)) < 2 && p.overtones);
    CHECK(pitchDetectNear(&g_work, g_x, 0, 200).hz == 0 && pitchDetectNear(&g_work, g_x, NAN, 200).hz == 0);
    // The string itself isn't an overtone; another string isn't it.
    tone(84, 8, 1, 0.1, 0.001);
    p = pitchDetectNear(&g_work, g_x, 82.41f, 200);
    CHECK(fabs(cents(p.hz, 84)) < 2 && !p.overtones);
    tone(110, 8, 1, 0.1, 0.001);
    CHECK(pitchDetectNear(&g_work, g_x, 82.41f, 200).hz == 0);
    // D3 and G3 together repeat like G1 (49 Hz): with a guitar's lowest note, one of them is read.
    tone(146.83, 6, 1, 0.1, 0.001);
    float both[PITCH_WINDOW];
    memcpy(both, g_x, sizeof(both));
    tone(196.0, 6, 1, 0.1, 0);
    for (int i = 0; i < PITCH_WINDOW; i++)
        g_x[i] += both[i];
    double alone = pitchDetect(&g_work, g_x).hz, hz = pitchDetectAbove(&g_work, g_x, 82.41f * powf(2, -350 / 1200.0f)).hz;
    printf("two strings: %.2f Hz alone, %.2f Hz above E2's reach\n", alone, hz);
    CHECK(alone > 0 && alone < 60);
    CHECK(hz == 0 || fabs(cents(hz, 146.83)) < 3 || fabs(cents(hz, 196.0)) < 3);  // Unclear, or one of them.
}

// --- The plucked note ---

typedef struct {
    int steady, unclear, wrong;  // Hops.
    double first_s;              // When the note was first read, seconds after the pluck.
    double hz;                   // The last steady one.
    float spread;
    bool overtones;
    PluckState last;
} Heard;

static MicRing g_ring;
static Tuner g_tuner;

// Plays the sound to a tuner that looks for target (0: any), in blocks of 10
// ms. A steady note over 15 cents from right counts as wrong.
static Heard listen(const float *x, int count, double target, double right, double plucked_s)
{
    Heard h = {.first_s = -1};
    static int16_t block[480 * 2];
    micRingClear(&g_ring);
    tunerInit(&g_tuner);
    tunerSetTarget(&g_tuner, (float)target);
    for (int at = 0; at + 480 <= count; at += 480) {
        for (int i = 0; i < 480; i++)
            block[i * 2] = block[i * 2 + 1] = (int16_t)lrintf(x[at + i] * 32767);
        micRingWrite(&g_ring, block, 480);
        tunerStep(&g_tuner, &g_ring);
        TunerReading r;
        while (tunerNext(&g_tuner, &r)) {
            h.last = r.state;
            h.unclear += r.state == PLUCK_UNCLEAR;
            if (r.state != PLUCK_STEADY)
                continue;
            h.steady++;
            h.wrong += fabs(cents(r.hz, right)) > 15;
            h.hz = r.hz;
            h.spread = r.spread;
            h.overtones = r.overtones;
            if (h.first_s < 0)
                h.first_s = (double)at / SIGNAL_RATE - plucked_s;
        }
    }
    return h;
}

#define SOUND_S 3
// Every string takes minutes with the sanitizers: those get some (make accuracy runs them all).
#ifdef __SANITIZE_ADDRESS__
#define STRING_STEP 6
#else
#define STRING_STEP 1
#endif
static float g_sound[SOUND_S * SIGNAL_RATE];

static void pluckInto(double hz, double level, double sharp)
{
    memset(g_sound, 0, sizeof(g_sound));
    signalPluck(g_sound, SOUND_S * SIGNAL_RATE, SIGNAL_RATE / 2, hz, level, sharp);
}

// Every string of every instrument, up to 40 cents off, through mic.
static void testStrings(const char *name, const MicModel *mic, double level, bool chosen, double most_off)
{
    static const double OFF[] = {-40, -11, 0, 23};
    int strings = 0, read = 0, wrong = 0;
    double worst = 0, slowest = 0;
    for (int i = INSTRUMENT_GUITAR; i < INSTRUMENT_CUSTOM; i++) {
        Tuning t = instrumentTuning(i, NULL);
        for (int s = 0; s < t.count; s++) {
            double note = tuningHz(t.notes[s], 440, 0), hz = note * pow(2, OFF[(i + s) % 4] / 1200);
            if (hz < PITCH_MIN_HZ || (i * 5 + s) % STRING_STEP)
                continue;  // The five-string bass's C1 is under what's read.
            strings++;
            pluckInto(hz, level, 6);
            signalThroughMic(g_sound, SOUND_S * SIGNAL_RATE, mic);
            Heard h = listen(g_sound, SOUND_S * SIGNAL_RATE, chosen ? note : 0, hz, 0.5);
            read += h.steady > 0;
            wrong += h.steady > 0 && fabs(cents(h.hz, hz)) > 15;
            if (h.steady > 0) {
                worst = fmax(worst, fabs(cents(h.hz, hz)));
                slowest = fmax(slowest, h.first_s);
            }
        }
    }
    printf("tuner, %s, %s: %d of %d strings read, %d wrong, worst %.2f cents, slowest %.2f s\n", name,
           chosen ? "string chosen" : "any note", read, strings, wrong, worst, slowest);
    CHECK(wrong == 0 && worst < most_off);
    if (chosen)
        CHECK(read == strings);
}

// The console's E2: its lowest partials gone, weak, some readings jump.
static void testWeakLowString(void)
{
    const MicModel mic = {.cut_hz = 350, .hold_s = 0.5, .noise_db = -75};
    for (int k = -2; k <= 2; k++) {
        double note = tuningHz(40, 440, 0), hz = note * pow(2, k * 20 / 1200.0);
        pluckInto(hz, 0.05, 5);
        signalThroughMic(g_sound, SOUND_S * SIGNAL_RATE, &mic);
        Heard h = listen(g_sound, SOUND_S * SIGNAL_RATE, note, hz, 0.5);
        printf("tuner, weak E2 %+d cents: level %.0f dB, %d steady hops, read %+.2f cents off, overtones %d\n", k * 20,
               pluckLevel(g_sound + SIGNAL_RATE / 2, SIGNAL_RATE), h.steady, cents(h.hz, hz), h.overtones);
        CHECK(h.steady == 0 || fabs(cents(h.hz, hz)) < 8);
        CHECK(h.steady > 0);
    }
}

// What isn't a plucked string gives no note.
static void testNotNotes(void)
{
    const MicModel mic = {.cut_hz = 100, .hold_s = 0.6, .noise_db = -75};
    memset(g_sound, 0, sizeof(g_sound));
    signalThroughMic(g_sound, SOUND_S * SIGNAL_RATE, &mic);
    Heard h = listen(g_sound, SOUND_S * SIGNAL_RATE, 0, 1, 0);
    CHECK(h.steady == 0 && h.unclear == 0 && h.last == PLUCK_IDLE);  // Silence.
    for (int n = 0; n < 3; n++) {  // Knocks and claps.
        memset(g_sound, 0, sizeof(g_sound));
        for (int k = 0; k < 4; k++)
            for (int i = 0; i < 4800; i++)
                g_sound[(k + 1) * 24000 + i] = (float)(0.5 * exp(-i / 700.0) * signalNoise());
        signalThroughMic(g_sound, SOUND_S * SIGNAL_RATE, &mic);
        h = listen(g_sound, SOUND_S * SIGNAL_RATE, n ? 82.41 : 0, 1, 0);
        CHECK(h.steady == 0);
    }
    for (int i = 0; i < SOUND_S * SIGNAL_RATE; i++) {  // A voice that slides (an octave a second) isn't one note.
        double t = (double)i / SIGNAL_RATE;
        g_sound[i] = (float)(0.2 * sin(2 * M_PI * 150 * (pow(2, t) - 1) / log(2)));
    }
    signalAddNoise(g_sound, SOUND_S * SIGNAL_RATE, -75);
    h = listen(g_sound, SOUND_S * SIGNAL_RATE, 0, 1, 0);
    CHECK(h.steady == 0 && h.unclear > 0);
}

// A room's noise: a rumble that comes and goes, then words (syllables whose
// pitch moves over two semitones each), at several levels and with a string chosen or not.
static void testRoomNoise(void)
{
    int steady = 0, unclear = 0, hops = 0;
    for (int n = 0; n < 24; n++) {
        double low = 0, loud = pow(10, -(20 + 3.0 * (n % 12)) / 20), phase = 0;
        for (int i = 0; i < SOUND_S * SIGNAL_RATE; i++) {
            double t = (double)i / SIGNAL_RATE, swell = 0.55 + 0.45 * sin(2 * M_PI * t * 0.7 + n);
            low += (signalNoise() - low) * 0.012;
            double syllable = fmod(t, 0.28) / 0.28, hz = 110 * pow(2, (n % 5 + 5 * syllable) / 12);
            phase += 2 * M_PI * hz / SIGNAL_RATE;
            double voice = sin(phase) + 0.6 * sin(2 * phase) + 0.4 * sin(3 * phase);
            g_sound[i] = (float)(n < 12 ? loud * 6 * swell * low : loud * 0.5 * sin(M_PI * syllable) * voice);
        }
        signalAddNoise(g_sound, SOUND_S * SIGNAL_RATE, -75);
        Heard h = listen(g_sound, SOUND_S * SIGNAL_RATE, n % 2 ? tuningHz(40 + 5 * (n % 6), 440, 0) : 0, 1, 0);
        steady += h.steady;
        unclear += n < 12 ? h.unclear : 0;
        hops += n < 12 ? SOUND_S * SIGNAL_RATE / PLUCK_HOP : 0;
    }
    printf("tuner, a room's rumble and words: %d steady hops (rumble: unclear in %d of %d)\n", steady, unclear, hops);
    CHECK(steady == 0);
}

// Scattered readings (the octave jumps the console showed) never make a note.
static void testScattered(void)
{
    Pluck p;
    pluckReset(&p);
    Pitch none = {0};
    for (int i = 0; i < 40; i++)
        pluckFeed(&p, -75, -120, &none);
    CHECK(p.state == PLUCK_IDLE);
    const float hz[] = {660.62f, 82.5f, 220.1f, 660.0f, 94.4f, 330.2f, 73.2f};
    for (int i = 0; i < 40; i++) {
        Pitch jump = {hz[i % 7], 0.9f, false};
        pluckFeed(&p, -50, -120, &jump);
        CHECK(p.state != PLUCK_STEADY);
    }
    CHECK(p.state == PLUCK_UNCLEAR && p.hz == 0);
    for (int i = 0; i < 100; i++)
        pluckFeed(&p, -75, -120, &none);
    // One odd reading among good ones doesn't spoil the note.
    for (int i = 0; i < 20; i++) {
        Pitch good = {i % 6 == 5 ? 220.0f : 110.0f, 0.95f, false};
        pluckFeed(&p, -40, -120, &good);
    }
    CHECK(p.state == PLUCK_STEADY && fabs(cents(p.hz, 110)) < 0.1 && p.spread < 0.1f);
    for (int i = 0; i < 30; i++)
        pluckFeed(&p, -75, -120, &none);
    CHECK(p.state == PLUCK_HELD && fabs(cents(p.hz, 110)) < 0.1);  // Kept after it's gone, for
    for (int i = 0; i < 1000; i++)
        pluckFeed(&p, -75, -120, &none);
    CHECK(p.state == PLUCK_HELD);  // half a minute,
    pluckFeed(&p, -66, -120, &none);     // through a noise of the room too,
    for (int i = 0; i < 100; i++)
        pluckFeed(&p, -75, -120, &none);
    CHECK(p.state == PLUCK_HELD && fabs(cents(p.hz, 110)) < 0.1);
    for (int i = 0; i < 1400; i++)
        pluckFeed(&p, -75, -120, &none);
    CHECK(p.state == PLUCK_IDLE && p.hz == 0);  // and no more.
}

// Two plucks in a row, the second while the first still sounds: the second's note shows.
static void testTwoPlucks(void)
{
    const MicModel mic = {.noise_db = -75};
    memset(g_sound, 0, sizeof(g_sound));
    signalPluck(g_sound, SOUND_S * SIGNAL_RATE, SIGNAL_RATE / 2, 110.0, 0.05, 3);
    for (int i = 2 * SIGNAL_RATE; i < SOUND_S * SIGNAL_RATE; i++)
        g_sound[i] = 0;  // Damped,
    signalPluck(g_sound, SOUND_S * SIGNAL_RATE, 2 * SIGNAL_RATE + 300, 146.83, 0.3, 3);  // and another string.
    signalThroughMic(g_sound, SOUND_S * SIGNAL_RATE, &mic);
    Heard h = listen(g_sound, SOUND_S * SIGNAL_RATE, 0, 146.83, 0.5);
    CHECK(h.steady > 10 && fabs(cents(h.hz, 146.83)) < 3);
}

// While one string rings its note never changes, drops out or jumps; the same
// string plucked again higher, another one, and a peg turned are followed.
static void testRinging(void)
{
    static const int NOTES[] = {45, 50, 55, 59, 64, 40};
    int frames;
    for (int n = 0; n < 6 && n * STRING_STEP < 18; n++) {
        RingString r = {.hz = tuningHz(NOTES[n], 440, 0) * pow(2, (n * 11 - 25) / 1200.0), .level = 0.12, .stiff = 0.00008, .life = 1.8,
                        .beat_hz = 0.6, .sharp = 10, .where = 0.18, .seed = n};
        for (int mic = 0; mic < 2; mic++) {
            ringClear();
            ringPluck(&r, 0.5, 9);
            ringThroughMic(mic, (unsigned)n + 1);
            ringListen(0, &frames);
            RingCount c = ringCount(r.hz, 0.5, RING_SECONDS);
            CHECK(c.first_s >= 0 && c.first_s < 0.3 && !c.notes && !c.wrong && !c.dropouts && !c.jumps);
        }
        RingString again = r;
        again.hz *= pow(2, 25 / 1200.0);
        ringClear();
        ringPluck(&r, 0.5, 2.0);
        ringPluck(&again, 2.0, 9);
        ringThroughMic(1, 1);
        ringListen(0, &frames);
        double followed = ringReached(again.hz, 2.0, 15);  // Its glide is in there too.
        CHECK(followed >= 0 && followed < 0.7);
        r.turn_s = 0.6;
        r.turn_cents = 30;
        ringClear();
        ringPluck(&r, 0.5, 9);
        ringThroughMic(0, 1);
        ringListen(0, &frames);
        followed = ringReached(r.hz * pow(2, 30 / 1200.0), 0.5 + 0.6 + RING_TURN_S, 8);
        CHECK(followed >= 0 && followed < 0.3);
    }
    // A low string picked hard and damped; after a quiet second, a high one that is its overtone, plucked gently, shows.
    int missed = 0;
    for (int k = 0; k < 8; k++) {
        RingString low = {.hz = k % 2 ? 82.41 : 110, .level = 0.06 + 0.04 * (k % 3), .stiff = 0.00008, .life = 1.5,
                          .beat_hz = 0.5, .sharp = 6, .where = 0.15 + 0.03 * (k % 4), .seed = k};
        RingString high = low;
        high.hz = k % 4 == 3 ? 246.9 : 329.6, high.level = 0.03 + 0.02 * (k % 3), high.seed = k + 13;
        ringClear();
        ringPluck(&low, 0.3, 1.8);
        ringClick(0.3, 0.3);
        ringPluck(&high, 3.2, 9);
        ringThroughMic(k % 4, (unsigned)k + 1);
        ringListen(0, &frames);
        double followed = ringReached(high.hz, 3.2, 15);
        missed += followed < 0 || followed > 1.0;
    }
    printf("a gentle high string after a quiet second: %d of 8 missed\n", missed);
    CHECK(missed == 0);
}

void testPluck(void)
{
    testScattered();
    CHECK(pluckLevel(NULL, 0) == -120 && pluckLevel((float[]){0, 0}, 2) == -120);
    CHECK(fabsf(pluckLevel((float[]){0.1f, -0.1f}, 2) + 20) < 0.01f);
}

void testTuner(void)
{
    const MicModel clean = {.noise_db = -75};
    const MicModel console = {.cut_hz = 100, .hold_s = 0.6, .noise_db = -75};
    const MicModel harsh = {.cut_hz = 200, .hold_s = 0.35, .noise_db = -70};
    testStrings("open microphone", &clean, 0.3, false, 6);
    testStrings("open microphone", &clean, 0.3, true, 6);
    testStrings("suppressed after 0.6 s", &console, 0.3, false, 8);
    testStrings("suppressed after 0.6 s", &console, 0.3, true, 8);
    testStrings("harsh suppressor", &harsh, 0.2, true, 10);
    testWeakLowString();
    testNotNotes();
    testRoomNoise();
    testTwoPlucks();
    testRinging();
}
