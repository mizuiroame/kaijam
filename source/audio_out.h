// SPDX-License-Identifier: MIT
// The sound output: a thread asks for small buffers and queues them. The
// engine doesn't know how; another output (audren) could take its place.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "playclock.h"

#define AUDIO_OUT_RATE 48000
#define AUDIO_OUT_BUFFERS 3
#define AUDIO_OUT_FRAMES_MAX 1024  // A buffer's.

// Makes the next frames samples, left and right. On the output's thread.
typedef void (*AudioOutFill)(void *context, int16_t *stereo, int frames);

// Numbers for Settings > Diagnostics.
typedef struct {
    unsigned gaps;         // Times the queue ran out: the sound was cut.
    unsigned slowest_us;   // The longest a buffer took to make.
    unsigned refused;      // Buffers the system didn't take.
    uint32_t buffer;       // Frames in a buffer now.
} AudioOutStats;

// buffer_frames: up to AUDIO_OUT_FRAMES_MAX. False if there's no sound output.
bool audioOutStart(AudioOutFill fill, void *context, int buffer_frames);
void audioOutStop(void);
// The size of the next buffers.
void audioOutSetBuffer(int buffer_frames);
PlayClock audioOutClock(void);
AudioOutStats audioOutStats(void);
