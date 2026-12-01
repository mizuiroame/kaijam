// SPDX-License-Identifier: MIT
#include "taptempo.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "metronome.h"

#define NS_PER_MINUTE 60000000000ull

void tapReset(TapTempo *t)
{
    memset(t, 0, sizeof(*t));
}

static int compareIntervals(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static int tempo(const TapTempo *t)
{
    if (t->count == 0)
        return 0;
    uint64_t sorted[TAP_INTERVALS];
    memcpy(sorted, t->intervals, sizeof(sorted));
    qsort(sorted, (size_t)t->count, sizeof(sorted[0]), compareIntervals);
    int middle = t->count / 2;
    uint64_t median = t->count % 2 ? sorted[middle] : (sorted[middle - 1] + sorted[middle]) / 2;
    return metroClampBpm((int)((NS_PER_MINUTE + median / 2) / median));
}

int tapAdd(TapTempo *t, uint64_t now_ns)
{
    bool first = t->last_ns == 0 || now_ns < t->last_ns || now_ns - t->last_ns > TAP_RESET_NS;
    if (first) {
        tapReset(t);
        t->last_ns = now_ns;
        return 0;
    }
    uint64_t since = now_ns - t->last_ns;
    if (since < TAP_BOUNCE_NS)
        return tempo(t);
    t->last_ns = now_ns;
    t->intervals[t->next] = since;
    t->next = (t->next + 1) % TAP_INTERVALS;
    if (t->count < TAP_INTERVALS)
        t->count++;
    return tempo(t);
}
