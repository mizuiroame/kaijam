// SPDX-License-Identifier: MIT
#include "pluck.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SILENCE_DB -120.0f
#define FLOOR_START_DB -80.0f
#define FLOOR_MIN_DB -95.0f
#define FLOOR_RISE_DB 0.06f     // Each hop: about 3 dB a second.
#define LOUD_OVER_FLOOR_DB 7.0f
#define LOUD_MIN_DB -78.0f
#define ONSET_JUMP_DB 8.0f      // Louder than three hops ago by this: plucked again.
#define SETTLE_HOPS 3           // The attack's noise doesn't count.
#define TAIL_HOPS 6             // After it's over, the window still holds it for a while.
#define MIN_AGREE 4             // Readings that agree make a note,
#define AGREE_CENTS 12.0f       // if they're within this of their middle,
#define AGREE_SHARE 0.7f        // and are this share of all.
#define ATTACK_CENTS 40.0f      // A pluck's note moves at most this from its attack's.
#define UNCLEAR_AFTER 25        // Hops (half a second) sounding with no note.
#define TAIL_DB 24.0f           // A note that far under its loudest isn't followed any more.
#define NOTICED_DB 14.0f        // No tone and less than this over the quiet: a noise of the room, not a pluck.
#define FORGET_HOPS 1400        // 30 seconds: the last note goes.
#define REFERENCE_HZ 440.0f

void pluckReset(Pluck *p)
{
    memset(p, 0, sizeof(*p));
    p->floor_db = FLOOR_START_DB;
    p->since_onset = -1;
    for (int i = 0; i < 4; i++)
        p->levels[i] = SILENCE_DB;
}

float pluckLevel(const float *samples, int count)
{
    double power = 0;
    for (int i = 0; i < count; i++)
        power += (double)samples[i] * samples[i];
    if (count <= 0 || !(power > 0))
        return SILENCE_DB;
    float db = (float)(10.0 * log10(power / count));
    return db > SILENCE_DB ? db : SILENCE_DB;
}

static int compareFloats(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

// The note the readings agree on, if they do.
static bool agree(Pluck *p)
{
    float sorted[PLUCK_READINGS], sum = 0, most = 0;
    int n = p->count, agreeing = 0, over = 0;
    if (n < MIN_AGREE)
        return false;
    memcpy(sorted, p->cents, sizeof(sorted));
    qsort(sorted, (size_t)n, sizeof(float), compareFloats);
    float middle = n % 2 ? sorted[n / 2] : (sorted[n / 2 - 1] + sorted[n / 2]) / 2;
    for (int i = 0; i < n; i++) {
        float off = fabsf(p->cents[i] - middle);
        if (off > AGREE_CENTS)
            continue;
        agreeing++;
        over += p->overtones[i];
        sum += p->cents[i];
        most = fmaxf(most, off);
    }
    if (agreeing < MIN_AGREE || (float)agreeing < AGREE_SHARE * (float)n)
        return false;
    float note = sum / (float)agreeing;
    if (p->steady_once && fabsf(note - p->attack_cents) > ATTACK_CENTS)
        return false;  // Only overtones are left: the attack's note stays.
    if (!p->steady_once)
        p->attack_cents = note;
    p->hz = REFERENCE_HZ * powf(2.0f, note / 1200.0f);
    p->spread = most;
    p->by_overtones = over * 2 > agreeing;
    return true;
}

static void onset(Pluck *p)
{
    p->since_onset = 0;
    p->count = p->next = 0;
    p->steady_once = false;
    p->loudest_db = 0;
    p->peak_db = SILENCE_DB;
    p->before = p->state == PLUCK_STEADY ? PLUCK_HELD : p->state;
    p->state = p->state == PLUCK_STEADY || p->state == PLUCK_HELD ? PLUCK_HELD : PLUCK_LISTENING;
}

// It has no note: say so, unless it was only a noise of the room.
static void noNote(Pluck *p)
{
    bool noise = p->count == 0 && p->loudest_db < NOTICED_DB;
    p->state = noise ? p->before : PLUCK_UNCLEAR;
    if (p->state != PLUCK_HELD)
        p->hz = 0;
}

static void follow(Pluck *p, float level_db, const Pitch *pitch)
{
    if (p->steady_once && level_db < p->peak_db - TAIL_DB) {
        p->state = PLUCK_HELD;  // What the microphone leaves of its end isn't in tune with it.
        return;
    }
    if (pitch->hz > 0 && p->since_onset >= SETTLE_HOPS) {
        p->cents[p->next] = 1200.0f * log2f(pitch->hz / REFERENCE_HZ);
        p->overtones[p->next] = pitch->overtones;
        p->next = (p->next + 1) % PLUCK_READINGS;
        if (p->count < PLUCK_READINGS)
            p->count++;
        if (agree(p)) {
            p->steady_once = true;
            p->state = PLUCK_STEADY;
        }
    }
    if (!p->steady_once && p->since_onset >= UNCLEAR_AFTER)
        noNote(p);
}

// It's over: its note stays a while, or there was none.
static void finish(Pluck *p)
{
    if (p->state == PLUCK_STEADY)
        p->state = PLUCK_HELD;
    if (!p->steady_once && p->since_loud == TAIL_HOPS && p->since_onset >= 0)
        noNote(p);
    if (p->since_loud >= FORGET_HOPS) {
        p->state = PLUCK_IDLE;
        p->hz = 0;
    }
}

static bool isLoud(const Pluck *p, float level_db)
{
    return level_db > p->floor_db + LOUD_OVER_FLOOR_DB && level_db > LOUD_MIN_DB;
}

bool pluckNeedsPitch(const Pluck *p, float level_db)
{
    return isLoud(p, level_db) || (p->since_onset >= 0 && p->since_loud < TAIL_HOPS);
}

void pluckFeed(Pluck *p, float level_db, const Pitch *pitch)
{
    float before = p->levels[2];  // Three hops ago.
    bool loud = isLoud(p, level_db);
    bool jump = loud && level_db > before + ONSET_JUMP_DB && (p->since_onset < 0 || p->since_onset > 4);
    if (loud && (!p->loud || jump) && (jump || p->since_loud > TAIL_HOPS || p->since_onset < 0))
        onset(p);
    else if (p->since_onset >= 0 && p->since_onset < 1000000)
        p->since_onset++;
    p->loud = loud;
    p->since_loud = loud ? 0 : p->since_loud < 1000000 ? p->since_loud + 1 : p->since_loud;
    p->peak_db = fmaxf(p->peak_db, level_db);
    p->loudest_db = fmaxf(p->loudest_db, level_db - p->floor_db);
    if (p->since_onset >= 0 && p->since_loud < TAIL_HOPS)
        follow(p, level_db, pitch);
    else
        finish(p);
    float rise = p->floor_db + FLOOR_RISE_DB;
    p->floor_db = fmaxf(level_db < rise ? level_db : rise, FLOOR_MIN_DB);
    memmove(p->levels + 1, p->levels, 3 * sizeof(float));
    p->levels[0] = level_db;
}
