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
#define ONSET_JUMP_DB 8.0f      // Louder than three hops ago by this: something began.
#define ATTACK_HIGH_DB 6.0f     // With this much more over the notes' range, it was a pluck.
#define STRONG_HIGH_DB 8.0f     // With as much there as the note's own attack, less this, surely.
#define RELEASED_HOPS 47        // After a second of quiet, whatever comes is a pluck.
#define SETTLE_HOPS 3           // The attack's noise doesn't count.
#define TAIL_HOPS 6             // After it's over, the window still holds it for a while.
#define MIN_AGREE 4             // Readings that agree make a note,
#define AGREE_CENTS 12.0f       // if they're within this of their middle,
#define AGREE_SHARE 0.7f        // and are this share of all.
#define INSIST_AGREE 6          // To change a note with no attack, this many,
#define INSIST_CLARITY 0.88f    // this clear.
#define NEAR_CENTS 60.0f        // A reading this near the note is the note's.
#define OVERTONE_CENTS 35.0f    // One this near an overtone of it is the same string's.
#define OVERTONES 10
#define ATTACK_HOPS 25          // A pluck (half a second) has this long to make a note.
#define ALERT_HOPS 60           // Over a second.
#define STEADY_HOPS 14          // A note with no reading for longer is only held.
#define UNCLEAR_AFTER 25        // Hops (half a second) sounding with no note.
#define TAIL_DB 24.0f           // A note that far under its loudest isn't followed any more.
#define NOTICED_DB 14.0f        // No tone and less than this over the quiet: a noise of the room, not a pluck.
#define FORGET_HOPS 1400        // 30 seconds: the last note goes.
#define EASE 0.12f              // How much of what's left the shown note moves, each reading;
#define EASE_FAR 0.35f          // more if it's
#define FAR_CENTS 5.0f          // further than this;
#define STEP_CENTS 2.5f         // and never more than this at once.
#define REFERENCE_HZ 440.0f

void pluckReset(Pluck *p)
{
    memset(p, 0, sizeof(*p));
    p->floor_db = FLOOR_START_DB;
    p->since_onset = -1;
    for (int i = 0; i < 4; i++)
        p->levels[i] = p->highs[i] = SILENCE_DB;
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

// --- Readings ---

static void readingsClear(PluckReadings *r)
{
    r->count = r->next = 0;
}

static void readingsAdd(PluckReadings *r, float cents, const Pitch *pitch)
{
    r->cents[r->next] = cents;
    r->clarity[r->next] = pitch->clarity;
    r->overtones[r->next] = pitch->overtones;
    r->next = (r->next + 1) % PLUCK_READINGS;
    if (r->count < PLUCK_READINGS)
        r->count++;
}

static int compareFloats(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

static float middle(const PluckReadings *r)
{
    float sorted[PLUCK_READINGS];
    int n = r->count;
    memcpy(sorted, r->cents, sizeof(sorted));
    qsort(sorted, (size_t)n, sizeof(float), compareFloats);
    return n % 2 ? sorted[n / 2] : (sorted[n / 2 - 1] + sorted[n / 2]) / 2;
}

// What the readings agree on.
typedef struct {
    float cents, spread, clarity;
    bool overtones;
} Agreed;

// False if fewer than least of them agree.
static bool agree(const PluckReadings *r, int least, Agreed *out)
{
    if (r->count < least)
        return false;
    float at = middle(r), sum = 0, clarity = 0, most = 0;
    int agreeing = 0, over = 0;
    for (int i = 0; i < r->count; i++) {
        float off = fabsf(r->cents[i] - at);
        if (off > AGREE_CENTS)
            continue;
        agreeing++;
        over += r->overtones[i];
        sum += r->cents[i];
        clarity += r->clarity[i];
        most = fmaxf(most, off);
    }
    if (agreeing < least || (float)agreeing < AGREE_SHARE * (float)r->count)
        return false;
    *out = (Agreed){sum / (float)agreeing, most, clarity / (float)agreeing, over * 2 > agreeing};
    return true;
}

// --- The note ---

// True if a note off cents over another is one of its overtones.
static bool isOvertone(float off)
{
    for (int k = 2; k <= OVERTONES; k++)
        if (fabsf(off - 1200.0f * log2f((float)k)) <= OVERTONE_CENTS)
            return true;
    for (int k = 5; k <= 7; k += 2)  // Two of them, read together.
        if (fabsf(off - 1200.0f * log2f((float)k / 2)) <= OVERTONE_CENTS)
            return true;
    return false;
}

static void show(Pluck *p, float cents)
{
    p->shown = cents;
    p->hz = REFERENCE_HZ * powf(2.0f, cents / 1200.0f);
}

// Let through again, perhaps: it hadn't what a pluck has over the notes' range.
static bool weakAttack(const Pluck *p)
{
    return p->attack_high_db < p->high_peak_db - STRONG_HIGH_DB;
}

static void lockOn(Pluck *p, const Agreed *a, float level_db)
{
    // The same note again goes on from where it was, unless it was surely plucked and is quite another place.
    float off = fabsf(a->cents - p->shown);
    bool same = p->locked && off <= (p->attacked && weakAttack(p) ? NEAR_CENTS : FAR_CENTS);
    if (same && off > FAR_CENTS)
        p->kept = p->other;  // It's eased to.
    if (!same) {
        p->previous = p->shown;
        p->kept = p->other;
        show(p, a->cents);
    }
    if (!p->locked || !same)
        p->peak_db = level_db;
    if (p->attacked)
        p->high_peak_db = p->attack_high_db;
    if (!same)
        p->fresh = !p->locked;
    p->locked = true;
    p->alert = false;
    p->attacked = false;
    p->since_kept = 0;
    p->spread = a->spread;
    p->by_overtones = a->overtones;
    readingsClear(&p->other);
}

// One more reading of the note: what shows eases toward their middle.
static void keep(Pluck *p, float cents, const Pitch *pitch)
{
    readingsAdd(&p->kept, cents, pitch);
    p->since_kept = 0;
    if (p->kept.count < 3)
        return;
    float left = middle(&p->kept) - p->shown;
    float step = left * (fabsf(left) > FAR_CENTS ? EASE_FAR : EASE);
    show(p, p->shown + (step > STEP_CENTS ? STEP_CENTS : step < -STEP_CENTS ? -STEP_CENTS : step));
    Agreed a;
    if (agree(&p->kept, MIN_AGREE, &a)) {
        p->spread = a.spread;
        p->by_overtones = a.overtones;
    }
}

// After an attack, what the readings agree on is the note, the same or another.
static void decide(Pluck *p, float level_db, float cents, const Pitch *pitch)
{
    Agreed a;
    readingsAdd(&p->other, cents, pitch);
    if (!agree(&p->other, MIN_AGREE, &a))
        return;
    // One that's an overtone of the note ringing: only if it was surely plucked, and it stays.
    // After a quiet second nothing rings, so it's another string.
    float off = a.cents - p->shown;
    bool overtone = !p->released && (isOvertone(off) || isOvertone(-off));
    if (overtone && weakAttack(p)) {
        p->attacked = false;
    } else if (!overtone || (p->other.count >= PLUCK_READINGS && a.clarity >= INSIST_CLARITY)) {
        lockOn(p, &a, level_db);
        p->alert = fabsf(off) <= NEAR_CENTS;
    }
}

// A reading with a note locked: the note's, its overtone's, or perhaps another's.
static void followLocked(Pluck *p, float level_db, float cents, const Pitch *pitch)
{
    float off = cents - p->shown;
    bool near = fabsf(off) <= NEAR_CENTS;
    if (p->attacked) {  // Whatever it is now.
        decide(p, level_db, cents, pitch);
        return;
    }
    bool tail = level_db < p->peak_db - TAIL_DB;
    if (near && tail)
        return;  // What the microphone leaves of its end isn't in tune with it.
    if (near) {
        if (!p->alert)
            readingsClear(&p->other);
        keep(p, cents, pitch);
        return;
    }
    if (isOvertone(off))
        return;  // The same string, with its low partials taken away.
    readingsAdd(&p->other, cents, pitch);
    Agreed a;
    // Two strings that sound together, or a faint one, repeat like a lower one:
    // a note that this would be an overtone of isn't taken, unless it's the one
    // there was before (it was taken for its overtone, and is back).
    bool back = !p->fresh && fabsf(cents - p->previous) <= NEAR_CENTS;
    if (isOvertone(-off) && !back)
        return;
    if (agree(&p->other, p->alert ? MIN_AGREE : INSIST_AGREE, &a) && (p->alert || a.clarity >= INSIST_CLARITY))
        lockOn(p, &a, level_db);
}

// It has no note: say so, unless it was only a noise of the room.
static void noNote(Pluck *p)
{
    bool noise = p->other.count == 0 && p->loudest_db < NOTICED_DB;
    bool weak = p->locked && weakAttack(p);
    p->attacked = false;
    if (weak) {
        p->state = PLUCK_HELD;
        return;
    }
    if (noise && (p->locked || p->before != PLUCK_STEADY)) {
        p->state = p->locked ? PLUCK_HELD : p->before;
        return;
    }
    p->locked = false;
    p->state = PLUCK_UNCLEAR;
    p->hz = 0;
}

// Something began: a pluck, unless the note that rings was only let through again.
static void onset(Pluck *p, bool attack)
{
    p->since_onset = 0;
    p->loudest_db = 0;
    if (p->locked && !attack)
        return;
    p->before = p->state == PLUCK_STEADY ? PLUCK_HELD : p->state;
    p->attacked = true;
    p->released = p->since_loud >= RELEASED_HOPS;
    p->since_attack = 0;
    p->attack_high_db = SILENCE_DB;
    readingsClear(&p->other);
    if (!p->locked)
        p->state = PLUCK_LISTENING;
}

static void follow(Pluck *p, float level_db, const Pitch *pitch)
{
    Agreed a;
    if (pitch->hz > 0 && p->since_onset >= SETTLE_HOPS) {
        float cents = 1200.0f * log2f(pitch->hz / REFERENCE_HZ);
        if (p->locked) {
            followLocked(p, level_db, cents, pitch);
        } else {
            readingsAdd(&p->other, cents, pitch);
            if (agree(&p->other, MIN_AGREE, &a))
                lockOn(p, &a, level_db);
        }
    }
    if (p->locked ? p->attacked && p->since_attack >= ATTACK_HOPS : p->since_onset >= UNCLEAR_AFTER)
        noNote(p);
}

// It's over: its note stays a while, or there was none.
static void finish(Pluck *p)
{
    if (p->since_loud == TAIL_HOPS && p->since_onset >= 0 && (p->attacked || !p->locked))
        noNote(p);
    if (p->since_loud >= FORGET_HOPS) {
        p->state = PLUCK_IDLE;
        p->locked = false;
        p->hz = 0;
    }
}

// --- Each hop ---

static bool isLoud(const Pluck *p, float level_db)
{
    return level_db > p->floor_db + LOUD_OVER_FLOOR_DB && level_db > LOUD_MIN_DB;
}

bool pluckNeedsPitch(const Pluck *p, float level_db)
{
    return isLoud(p, level_db) || (p->since_onset >= 0 && p->since_loud < TAIL_HOPS);
}

static void begin(Pluck *p, bool loud, float level_db, float high_db)
{
    bool jump = loud && level_db > p->levels[2] + ONSET_JUMP_DB && (p->since_onset < 0 || p->since_onset > 4);
    bool fresh = loud && !p->loud && (p->since_loud > TAIL_HOPS || p->since_onset < 0);
    bool attack = p->since_loud >= RELEASED_HOPS || high_db > p->highs[2] + ATTACK_HIGH_DB;
    if (jump || fresh)
        onset(p, attack);
    else if (p->since_onset >= 0 && p->since_onset < 1000000)
        p->since_onset++;
}

static void push(float values[4], float v)
{
    memmove(values + 1, values, 3 * sizeof(float));
    values[0] = v;
}

void pluckFeed(Pluck *p, float level_db, float high_db, const Pitch *pitch)
{
    bool loud = isLoud(p, level_db);
    begin(p, loud, level_db, high_db);
    p->loud = loud;
    p->since_loud = loud ? 0 : p->since_loud < 1000000 ? p->since_loud + 1 : p->since_loud;
    p->since_kept += p->since_kept < 1000000;
    p->since_attack += p->since_attack < 1000000;
    p->alert = p->alert && p->since_attack < ALERT_HOPS;
    p->peak_db = fmaxf(p->peak_db, level_db);
    if (p->attacked)
        p->attack_high_db = fmaxf(p->attack_high_db, high_db);
    p->loudest_db = fmaxf(p->loudest_db, level_db - p->floor_db);
    if (p->since_onset >= 0 && p->since_loud < TAIL_HOPS)
        follow(p, level_db, pitch);
    else
        finish(p);
    if (p->locked)
        p->state = p->since_kept <= STEADY_HOPS && p->since_loud < TAIL_HOPS ? PLUCK_STEADY : PLUCK_HELD;
    float rise = p->floor_db + FLOOR_RISE_DB;
    p->floor_db = fmaxf(level_db < rise ? level_db : rise, FLOOR_MIN_DB);
    push(p->levels, level_db);
    push(p->highs, high_db);
}
