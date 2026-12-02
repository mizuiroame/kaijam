// How steady the tuner's reading is while one string rings, and how soon it
// follows another string or a peg being turned: numbers, to compare one tuner
// with another. (make ringing)
#include "ringing.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "signals.h"
#include "tuner.h"
#include "tuning.h"

static MicRing g_mic;
static Tuner g_tuner;
static float g_sound[RING_SECONDS * SIGNAL_RATE];
static RingShown g_shown[RING_FRAMES];
static int g_frames;
static double g_lowest;

void ringSetLowest(double lowest)
{
    g_lowest = lowest;
}

static double cents(double hz, double right)
{
    return 1200 * log2(hz / right);
}

void ringClear(void)
{
    memset(g_sound, 0, sizeof(g_sound));
}

// Each partial is two of them, a little apart (the string's two ways of
// moving beat), and dies at its own pace; the pitch starts sharp and settles.
void ringPluck(const RingString *s, double start_s, double stop_s)
{
    int start = (int)(start_s * SIGNAL_RATE), stop = (int)(stop_s * SIGNAL_RATE), n = RING_SECONDS * SIGNAL_RATE;
    for (int h = 1; h <= 24; h++) {
        double f = s->hz * h * sqrt((1 + s->stiff * h * h) / (1 + s->stiff));
        if (f > 9000)
            break;
        double odd = 0.5 + 0.5 * sin(h * 2.399 + s->seed), loud = s->level * (fabs(sin(M_PI * h * s->where)) + 0.05) / h;
        double life = s->life / (1 + 0.22 * (h - 1)) * (0.5 + odd), apart = s->beat_hz * (0.4 + odd);
        for (int way = 0; way < 2; way++) {
            double phase = h + way * 2.1 + s->seed, share = way ? 0.35 : 0.65, step = 0, dies = 1, damp = 1;
            for (int i = start; i < n && damp > 1e-4; i++) {
                double t = (double)(i - start) / SIGNAL_RATE;
                if ((i - start) % 64 == 0) {  // The slow things, now and then.
                    double turned = s->turn_cents * (t - s->turn_s) / RING_TURN_S;
                    turned = t < s->turn_s ? 0 : fabs(turned) > fabs(s->turn_cents) ? s->turn_cents : turned;
                    step = 2 * M_PI * (f * pow(2, (s->sharp * exp(-t / 0.25) + turned) / 1200) + way * apart) / SIGNAL_RATE;
                    dies = exp(-t / life);
                }
                damp = i > stop ? damp * 0.99896 : 1;  // 20 ms.
                phase += step;
                g_sound[i] += (float)(share * loud * damp * (t < 0.004 ? t / 0.004 : 1) * dies * sin(phase));
            }
        }
    }
}

void ringClick(double at_s, double level)
{
    int start = (int)(at_s * SIGNAL_RATE), n = RING_SECONDS * SIGNAL_RATE;
    for (int i = start; i < start + SIGNAL_RATE * 6 / 1000 && i < n; i++)
        g_sound[i] += (float)(level * signalNoise() * (1 - (double)(i - start) / (SIGNAL_RATE * 6 / 1000)));
}

void ringThroughMic(int mic, unsigned seed)
{
    static const MicModel MICS[RING_MICS] = {
        {.noise_db = -75},
        {.cut_hz = 100, .hold_s = 0.6, .noise_db = -75, .chatter = 0},
        {.cut_hz = 100, .hold_s = 1.2, .noise_db = -75, .chatter = 1},
        {.cut_hz = 200, .hold_s = 0.35, .noise_db = -72, .chatter = 1},
    };
    MicModel m = MICS[mic];
    m.seed = seed;
    signalThroughMic(g_sound, RING_SECONDS * SIGNAL_RATE, &m);
}

const RingShown *ringListen(double target, int *frames)
{
    static int16_t block[480 * 2];
    micRingClear(&g_mic);
    tunerInit(&g_tuner);
    tunerSetTarget(&g_tuner, (float)target);
    tunerSetLowest(&g_tuner, (float)g_lowest);
    g_frames = 0;
    for (int at = 0; at + 480 <= RING_SECONDS * SIGNAL_RATE; at += 480) {
        for (int i = 0; i < 480; i++)
            block[i * 2] = block[i * 2 + 1] = (int16_t)lrintf(fmaxf(-1, fminf(1, g_sound[at + i])) * 32767);
        micRingWrite(&g_mic, block, 480);
        tunerStep(&g_tuner, &g_mic);
        TunerReading r;
        while (g_frames < RING_FRAMES && tunerNext(&g_tuner, &r))
            g_shown[g_frames++] = (RingShown){(double)(at + 480) / SIGNAL_RATE, r.hz, r.state};
    }
    *frames = g_frames;
    return g_shown;
}

// What the screen did between from and to (seconds), for a note that stays at right hertz.
RingCount ringCount(double right, double from, double to)
{
    RingCount c = {.first_s = -1};
    double before = 0;
    PluckState state = PLUCK_IDLE;
    for (int i = 0; i < g_frames; i++) {
        const RingShown *s = &g_shown[i];
        if (s->s < from || s->s > to)
            continue;
        if (c.first_s < 0 && s->hz <= 0)
            continue;
        if (c.first_s < 0)
            c.first_s = s->s - from;
        c.frames++;
        c.dropouts += before > 0 && s->hz <= 0;
        c.blank += s->hz <= 0;
        c.flickers += c.frames > 1 && s->state != state && (s->state == PLUCK_STEADY || state == PLUCK_STEADY);
        state = s->state;
        if (s->hz > 0) {
            double off = cents(s->hz, right), step = before > 0 ? fabs(cents(s->hz, before)) : 0;
            double octaves = fabs(off) / 1200;
            c.wrong += fabs(off) > 60;
            c.octaves += fabs(off) > 60 && fabs(octaves - round(octaves)) < 0.05;
            c.notes += step > 50;
            c.jumps += step > 3 && step <= 50;
            c.biggest = step <= 50 ? fmax(c.biggest, step) : c.biggest;
            c.sum += step <= 50 ? step : 0;
            c.worst = fabs(off) <= 60 ? fmax(c.worst, fabs(off)) : c.worst;
        }
        before = s->hz > 0 ? s->hz : before;
    }
    return c;
}

// When, from after s seconds on, it shows within reach of right and stays so for half a second. -1: never.
double ringReached(double right, double after, double reach)
{
    for (int i = 0; i < g_frames; i++) {
        if (g_shown[i].s < after)
            continue;
        bool stays = true;
        for (int k = i; k < g_frames && g_shown[k].s < g_shown[i].s + 0.5; k++)
            stays = stays && g_shown[k].hz > 0 && fabs(cents(g_shown[k].hz, right)) <= reach;
        if (stays)
            return g_shown[i].s - after;
    }
    return -1;
}
