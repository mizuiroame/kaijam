// SPDX-License-Identifier: MIT
// The output through audout, as KaiPlayer's and KaiRadio's, with 3 buffers of
// 480 frames (10 ms) instead of 2048: 20 to 30 ms are queued. The buffers are
// 0x1000 bytes; how much of them is used (data_size) can change while it plays.
#include "audio_out.h"

#include <stdatomic.h>
#include <string.h>

#include <switch.h>

#define BUFFER_BYTES 0x1000
#define FRAME_BYTES (2 * sizeof(s16))
#define WAIT_NS 20000000ull
#define STACK_SIZE 0x10000
#define PRIORITY 0x2B
#define RELEASED_MAX 8  // audoutGetReleasedAudioOutBuffer may write more than one pointer.

_Static_assert(AUDIO_OUT_FRAMES_MAX * 4 <= BUFFER_BYTES, "a buffer holds the biggest size");

static u8 g_memory[AUDIO_OUT_BUFFERS][BUFFER_BYTES] __attribute__((aligned(0x1000)));
static AudioOutBuffer g_buffers[AUDIO_OUT_BUFFERS];
static bool g_queued[AUDIO_OUT_BUFFERS];
static Thread g_thread;
static AudioOutFill g_fill;
static void *g_context;
static bool g_open;
static _Atomic bool g_running;
static _Atomic int g_frames;
static _Atomic unsigned g_gaps, g_slowest_us, g_refused;
static SharedClock g_clock;
static u64 g_played;  // The output thread's.

static int clampFrames(int frames)
{
    return frames < 120 ? 120 : frames > AUDIO_OUT_FRAMES_MAX ? AUDIO_OUT_FRAMES_MAX : frames;
}

static void fillBuffer(int i)
{
    AudioOutBuffer *b = &g_buffers[i];
    int frames = atomic_load_explicit(&g_frames, memory_order_relaxed);
    u64 start = armGetSystemTick();
    g_fill(g_context, b->buffer, frames);
    unsigned us = (unsigned)(armTicksToNs(armGetSystemTick() - start) / 1000);
    if (us > atomic_load_explicit(&g_slowest_us, memory_order_relaxed))
        atomic_store_explicit(&g_slowest_us, us, memory_order_relaxed);
    b->data_size = (u64)frames * FRAME_BYTES;
    armDCacheFlush(b->buffer, BUFFER_BYTES);
    if (R_SUCCEEDED(audoutAppendAudioOutBuffer(b))) {
        g_queued[i] = true;
    } else {
        atomic_fetch_add(&g_refused, 1);
        g_played += (u64)frames;  // Never heard, but made: the clock counts what's made.
    }
}

// The buffers that have been played are free again, and the clock moves on.
static void takePlayed(void)
{
    u32 frames = 0, count = 0;
    AudioOutBuffer *released[RELEASED_MAX] = {0};
    audoutWaitPlayFinish(released, &count, WAIT_NS);
    for (int i = 0; i < AUDIO_OUT_BUFFERS; i++) {
        bool contains = true;
        if (g_queued[i] && R_SUCCEEDED(audoutContainsAudioOutBuffer(&g_buffers[i], &contains)) && !contains) {
            g_queued[i] = false;
            frames += (u32)(g_buffers[i].data_size / FRAME_BYTES);
        }
    }
    if (!frames)
        return;
    g_played += frames;
    PlayClock clock = {g_played, armTicksToNs(armGetSystemTick()), (u32)atomic_load(&g_frames)};
    sharedClockSet(&g_clock, &clock);
}

static void outputThread(void *arg)
{
    (void)arg;
    bool started = false;
    while (atomic_load(&g_running)) {
        int queued = 0;
        for (int i = 0; i < AUDIO_OUT_BUFFERS; i++)
            queued += g_queued[i];
        if (started && queued == 0)
            atomic_fetch_add(&g_gaps, 1);
        for (int i = 0; i < AUDIO_OUT_BUFFERS; i++)
            if (!g_queued[i])
                fillBuffer(i);
        started = true;
        takePlayed();
    }
}

static bool startThread(void)
{
    atomic_store(&g_running, true);
    if (R_FAILED(threadCreate(&g_thread, outputThread, NULL, NULL, STACK_SIZE, PRIORITY, -2))) {
        atomic_store(&g_running, false);
        return false;
    }
    if (R_SUCCEEDED(threadStart(&g_thread)))
        return true;
    atomic_store(&g_running, false);
    threadClose(&g_thread);
    return false;
}

bool audioOutStart(AudioOutFill fill, void *context, int buffer_frames)
{
    g_fill = fill;
    g_context = context;
    atomic_store(&g_frames, clampFrames(buffer_frames));
    for (int i = 0; i < AUDIO_OUT_BUFFERS; i++) {
        g_buffers[i] = (AudioOutBuffer){.buffer = g_memory[i], .buffer_size = BUFFER_BYTES};
        g_queued[i] = false;
    }
    if (R_FAILED(audoutInitialize()))
        return false;
    g_open = audoutGetChannelCount() == 2 && audoutGetPcmFormat() == PcmFormat_Int16 &&
             audoutGetSampleRate() == AUDIO_OUT_RATE && R_SUCCEEDED(audoutStartAudioOut()) && startThread();
    if (!g_open)
        audoutExit();
    return g_open;
}

void audioOutStop(void)
{
    if (!g_open)
        return;
    g_open = false;
    atomic_store(&g_running, false);
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
    audoutStopAudioOut();
    bool flushed;
    audoutFlushAudioOutBuffers(&flushed);
    audoutExit();
}

void audioOutSetBuffer(int buffer_frames)
{
    atomic_store(&g_frames, clampFrames(buffer_frames));
}

PlayClock audioOutClock(void)
{
    return sharedClockGet(&g_clock);
}

AudioOutStats audioOutStats(void)
{
    return (AudioOutStats){atomic_load(&g_gaps), atomic_load(&g_slowest_us), atomic_load(&g_refused),
                           (uint32_t)atomic_load(&g_frames)};
}
