// SPDX-License-Identifier: MIT
#include "livetap.h"

#define FIELD_BITS 16
#define FIELD_MASK 0xFFFu

static bool wasDown(const LiveTap *t, uint32_t id)
{
    for (int i = 0; i < t->down_count; i++)
        if (t->down[i] == id)
            return true;
    return false;
}

int liveTapUpdate(LiveTap *t, const LiveZone *zone, const LiveFinger *fingers, int count, uint64_t held)
{
    int taps = 0;
    count = count < 0 ? 0 : count > LIVE_FINGERS ? LIVE_FINGERS : count;
    for (int i = 0; i < count; i++) {
        const LiveFinger *f = &fingers[i];
        bool inside = zone->w > 0 && f->x >= zone->x && f->x < zone->x + zone->w && f->y >= zone->y &&
                      f->y < zone->y + zone->h;
        taps += inside && !wasDown(t, f->id);
    }
    taps += (held & ~t->held & zone->buttons) != 0;
    for (int i = 0; i < count; i++)
        t->down[i] = fingers[i].id;
    t->down_count = count;
    t->held = held;
    t->most_fingers = count > t->most_fingers ? count : t->most_fingers;
    return taps;
}

static uint64_t field(int v, int at)
{
    return (uint64_t)((uint32_t)(v < 0 ? 0 : v) & FIELD_MASK) << (at * FIELD_BITS);
}

uint64_t liveZonePack(const LiveZone *zone)
{
    return field(zone->x, 0) | field(zone->y, 1) | field(zone->w, 2) | field(zone->h, 3);
}

void liveZoneUnpack(uint64_t packed, LiveZone *zone)
{
    zone->x = (int)(packed & FIELD_MASK);
    zone->y = (int)(packed >> FIELD_BITS & FIELD_MASK);
    zone->w = (int)(packed >> (2 * FIELD_BITS) & FIELD_MASK);
    zone->h = (int)(packed >> (3 * FIELD_BITS) & FIELD_MASK);
}
