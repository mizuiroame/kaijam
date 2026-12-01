// SPDX-License-Identifier: MIT
// The microphone through audin: the same calls, in the same order and with
// the same sizes as mictest, which worked on the console (16 buffers of 10
// ms, a thread that only moves sound, 8 pointers for the released ones). It
// stops at the first error.
#include "mic.h"

#include <stdatomic.h>
#include <string.h>

#include <switch.h>

#include "micring.h"

#define BUFFERS 16
#define BUFFERS_MIN 4    // Fewer queued than this: it isn't started.
#define FRAMES 480       // 10 ms.
#define CHANNELS 2
#define DATA_BYTES (FRAMES * CHANNELS * 2)
#define ROOM 0x1000
#define RELEASED_MAX 8   // audinGetReleasedAudioInBuffer may write 5 pointers.
#define WAIT_NS 100000000ull
#define STALL_MAX 30     // Waits with no sound before giving up.
#define GAP_US 15000
#define STACK 0x10000
#define CAPTURE_PRIORITY 0x2B  // As the sound output's,
#define TUNER_PRIORITY 0x31    // and as KaiPlayer's background work.
#define TUNER_REST_NS 5000000ull

static u8 g_room[BUFFERS][ROOM] __attribute__((aligned(0x1000)));
static AudioInBuffer g_buffers[BUFFERS];
static MicRing g_ring;
static Tuner *g_tuner;
static Thread g_capture, g_listen;
static bool g_open;                // The app's thread.
static const char *g_step = "";    // The same: of the last open.
static Result g_code;
static _Atomic bool g_stop, g_failed;
static _Atomic u32 g_failed_code;
static _Atomic int g_gaps, g_stalls;
static _Atomic unsigned g_slowest_us;

// --- The capture thread ---

static bool isOurs(const AudioInBuffer *b)
{
    for (int i = 0; i < BUFFERS; i++)
        if (b == &g_buffers[i])
            return true;
    return false;
}

static void giveUp(Result rc)
{
    atomic_store(&g_failed_code, rc);
    atomic_store(&g_failed, true);
}

static void countGap(u64 *last_tick)
{
    u64 now = armGetSystemTick();
    if (*last_tick && armTicksToNs(now - *last_tick) / 1000 > GAP_US)
        atomic_fetch_add(&g_gaps, 1);
    *last_tick = now;
}

// Puts the buffer's sound in the ring and the buffer back in the queue. False: give up.
static bool take(AudioInBuffer *b, u64 *last_tick)
{
    if (!isOurs(b)) {
        giveUp(0);
        return false;
    }
    armDCacheFlush(b->buffer, ROOM);
    u64 bytes = b->data_size > DATA_BYTES ? DATA_BYTES : b->data_size;
    micRingWrite(&g_ring, b->buffer, (int)(bytes / (CHANNELS * 2)));
    countGap(last_tick);
    Result rc = audinAppendAudioInBuffer(b);
    if (R_FAILED(rc))
        giveUp(rc);
    return R_SUCCEEDED(rc);
}

static void captureThread(void *arg)
{
    (void)arg;
    int quiet_waits = 0;
    u64 last_tick = 0;
    while (!atomic_load(&g_stop) && !atomic_load(&g_failed)) {
        AudioInBuffer *released[RELEASED_MAX] = {0};
        u32 count = 0;
        Result rc = audinWaitCaptureFinish(released, &count, WAIT_NS);
        if (R_FAILED(rc) || count == 0) {
            atomic_fetch_add(&g_stalls, 1);
            if (++quiet_waits > STALL_MAX)
                giveUp(rc);
            continue;
        }
        quiet_waits = 0;
        for (u32 i = 0; i < count && i < RELEASED_MAX && take(released[i], &last_tick); i++) {
        }
    }
}

// --- The tuner's thread ---

static void listenThread(void *arg)
{
    (void)arg;
    while (!atomic_load(&g_stop)) {
        u64 start = armGetSystemTick();
        int hops = tunerStep(g_tuner, &g_ring);
        unsigned us = hops ? (unsigned)(armTicksToNs(armGetSystemTick() - start) / 1000) / (unsigned)hops : 0;
        if (us > atomic_load(&g_slowest_us))
            atomic_store(&g_slowest_us, us);
        svcSleepThread(TUNER_REST_NS);
    }
}

// --- The app's thread ---

static bool failed(const char *step, Result rc)
{
    if (R_SUCCEEDED(rc))
        return false;
    g_step = step;
    g_code = rc;
    return true;
}

static bool queueBuffers(void)
{
    for (int i = 0; i < BUFFERS; i++) {
        memset(g_room[i], 0, ROOM);
        armDCacheFlush(g_room[i], ROOM);
        g_buffers[i] = (AudioInBuffer){.buffer = g_room[i], .buffer_size = ROOM, .data_size = DATA_BYTES};
        if (failed("append", audinAppendAudioInBuffer(&g_buffers[i])))
            return i >= BUFFERS_MIN;
    }
    return true;
}

static void closeThread(Thread *t)
{
    threadWaitForExit(t);  // It looks at g_stop at least every 100 ms.
    threadClose(t);
}

static bool startThread(Thread *t, ThreadFunc run, int priority)
{
    if (failed("thread", threadCreate(t, run, NULL, NULL, STACK, priority, -2)))
        return false;
    if (!failed("thread", threadStart(t)))
        return true;
    threadClose(t);
    return false;
}

static bool startThreads(void)
{
    if (!startThread(&g_capture, captureThread, CAPTURE_PRIORITY))
        return false;
    if (startThread(&g_listen, listenThread, TUNER_PRIORITY))
        return true;
    atomic_store(&g_stop, true);
    closeThread(&g_capture);
    return false;
}

static void wipe(void)
{
    memset(g_room, 0, sizeof(g_room));
    micRingClear(&g_ring);
    tunerInit(g_tuner);  // Its windows of samples too.
}

// Between audinInitialize and audinExit. False if it can't listen.
static bool begin(void)
{
    if (audinGetSampleRate() != PITCH_RATE || audinGetPcmFormat() != PcmFormat_Int16 ||
        audinGetChannelCount() != CHANNELS) {
        g_step = "format";
        return false;
    }
    if (!queueBuffers() || failed("start", audinStartAudioIn()))
        return false;
    if (startThreads())
        return true;
    audinStopAudioIn();
    return false;
}

bool micOpen(Tuner *tuner)
{
    if (g_open)
        return true;
    g_tuner = tuner;
    g_step = "";
    g_code = 0;
    atomic_store(&g_stop, false);
    atomic_store(&g_failed, false);
    atomic_store(&g_gaps, 0);
    atomic_store(&g_stalls, 0);
    atomic_store(&g_slowest_us, 0);
    wipe();
    if (failed("initialize", audinInitialize()))
        return false;
    g_open = begin();
    if (!g_open) {
        audinExit();
        wipe();
    }
    return g_open;
}

void micClose(void)
{
    if (!g_open)
        return;
    g_open = false;
    atomic_store(&g_stop, true);
    closeThread(&g_capture);
    closeThread(&g_listen);
    audinStopAudioIn();
    audinExit();
    wipe();
}

MicStatus micStatus(void)
{
    MicStatus s = {.open = g_open, .failed = atomic_load(&g_failed), .step = g_step, .code = g_code,
                   .gaps = atomic_load(&g_gaps), .stalls = atomic_load(&g_stalls),
                   .written = micRingWritten(&g_ring), .slowest_us = atomic_load(&g_slowest_us)};
    if (s.failed) {
        s.step = "capture";
        s.code = atomic_load(&g_failed_code);
    }
    return s;
}
