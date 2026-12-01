// SPDX-License-Identifier: MIT
#include "beatlight.h"

#include <string.h>

#define AHEAD_MAX_FRAMES (METRO_RATE / 5)  // How far past the newest pulse one is worked out.

void beatLightReset(BeatLight *b)
{
    memset(b, 0, sizeof(*b));
}

void beatLightPush(BeatLight *b, const MetroPulse *pulse)
{
    b->kept[b->next] = *pulse;
    b->next = (b->next + 1) % BEAT_LIGHT_KEPT;
    if (b->count < BEAT_LIGHT_KEPT)
        b->count++;
}

static const MetroPulse *newest(const BeatLight *b, int back)
{
    return &b->kept[(b->next - 1 - back + 2 * BEAT_LIGHT_KEPT) % BEAT_LIGHT_KEPT];
}

// The pulse after p that's at or before t, worked out from its tempo: one not rendered yet.
static MetroPulse ahead(const MetroPulse *p, int64_t t)
{
    MetroPulse next = *p;
    uint32_t interval = p->bpm && p->subdivision ? metroInterval(p->bpm, p->subdivision) : 0;
    while (interval && p->beats && t - (int64_t)next.frame >= (int64_t)interval) {
        next.frame += interval;
        if (++next.sub >= next.subdivision) {
            next.sub = 0;
            next.beat = (uint8_t)((next.beat + 1) % next.beats);
            next.accent = METER_NORMAL;
        }
    }
    return next;
}

bool beatLightAt(const BeatLight *b, int64_t heard, int64_t delay, BeatShown *out)
{
    int64_t t = heard - delay;
    for (int i = 0; i < b->count; i++) {
        MetroPulse p = *newest(b, i);
        if ((int64_t)p.frame > t)
            continue;
        if (i == 0 && delay < 0 && t - (int64_t)p.frame <= 4 * METRO_RATE + AHEAD_MAX_FRAMES)
            p = ahead(&p, t);
        *out = (BeatShown){p.beat, p.sub, p.accent, (uint32_t)(t - (int64_t)p.frame)};
        return true;
    }
    return false;
}

int64_t playClockHeard(const PlayClock *clock, uint64_t now_ns)
{
    uint64_t since = now_ns > clock->tick_ns ? now_ns - clock->tick_ns : 0;
    uint64_t most = 2ull * clock->buffer;
    uint64_t frames = since > 1000000000ull ? most : since * METRO_RATE / 1000000000ull;
    return (int64_t)(clock->frame + (frames < most ? frames : most));
}
