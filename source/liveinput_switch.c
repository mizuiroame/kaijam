// SPDX-License-Identifier: MIT
#include "liveinput.h"

#include <stdatomic.h>

#include <switch.h>

#define STACK 0x8000
#define PRIORITY 0x2B
#define REST_NS 4000000ull
#define TAPS 32
#define SCREEN_W 1280
#define SCREEN_H 720
#define PANEL_W 1920  // In case the touch panel reports its own resolution.

static Engine *g_engine;
static Thread g_thread;
static bool g_started;
static _Atomic bool g_running, g_clicks;
static _Atomic u64 g_zone, g_buttons;
static _Atomic int g_kind, g_most;
static u64 g_tap_items[TAPS];
static Spsc g_taps;

static int readFingers(LiveFinger out[LIVE_FINGERS])
{
    static bool full_hd;  // Seen coordinates beyond 1280x720: scale them down.
    HidTouchScreenState state = {0};
    if (hidGetTouchScreenStates(&state, 1) == 0)
        return 0;
    int count = state.count < LIVE_FINGERS ? (int)state.count : LIVE_FINGERS;
    for (int i = 0; i < count; i++)
        full_hd |= state.touches[i].x >= SCREEN_W || state.touches[i].y >= SCREEN_H;
    for (int i = 0; i < count; i++) {
        int x = (int)state.touches[i].x, y = (int)state.touches[i].y;
        out[i] = (LiveFinger){state.touches[i].finger_id, full_hd ? x * SCREEN_W / PANEL_W : x,
                              full_hd ? y * SCREEN_W / PANEL_W : y};
    }
    return count;
}

static void tapped(void)
{
    if (atomic_load(&g_clicks)) {
        EngineCommand c = {.type = ENGINE_CLICK, .kind = atomic_load(&g_kind), .accent = METER_MEDIUM};
        engineSend(g_engine, ENGINE_FROM_LIVE, &c);
    }
    u64 now = armTicksToNs(armGetSystemTick());
    spscPush(&g_taps, &now);
}

static void liveThread(void *arg)
{
    (void)arg;
    static LiveTap tap;
    PadState pad;
    padInitializeDefault(&pad);
    while (atomic_load(&g_running)) {
        LiveFinger fingers[LIVE_FINGERS];
        LiveZone zone;
        liveZoneUnpack(atomic_load(&g_zone), &zone);
        zone.buttons = atomic_load(&g_buttons);
        padUpdate(&pad);
        int count = readFingers(fingers);
        for (int n = liveTapUpdate(&tap, &zone, fingers, count, padGetButtons(&pad)); n > 0; n--)
            tapped();
        atomic_store(&g_most, tap.most_fingers);
        svcSleepThread(REST_NS);
    }
}

bool liveInputStart(Engine *engine)
{
    g_engine = engine;
    spscInit(&g_taps, g_tap_items, sizeof(u64), TAPS);
    atomic_store(&g_running, true);
    if (R_FAILED(threadCreate(&g_thread, liveThread, NULL, NULL, STACK, PRIORITY, -2)))
        return false;
    g_started = R_SUCCEEDED(threadStart(&g_thread));
    if (!g_started)
        threadClose(&g_thread);
    return g_started;
}

void liveInputStop(void)
{
    if (!g_started)
        return;
    g_started = false;
    atomic_store(&g_running, false);
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
}

void liveInputSetZone(const LiveZone *zone, bool clicks, int click_kind)
{
    atomic_store(&g_zone, liveZonePack(zone));
    atomic_store(&g_buttons, zone->buttons);
    atomic_store(&g_clicks, clicks);
    atomic_store(&g_kind, click_kind);
}

bool liveInputNextTap(uint64_t *ns)
{
    return spscPop(&g_taps, ns);
}

int liveInputMostFingers(void)
{
    return atomic_load(&g_most);
}
