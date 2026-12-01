// How long the sound and the tuner take on this PC, without sanitizers.
#include <math.h>
#include <stdio.h>
#include <time.h>

#include "engine.h"
#include "pitch.h"

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int main(void)
{
    static Engine engine;
    static int16_t out[480 * 2];
    engineInit(&engine);
    for (int i = 0; i < ENGINE_VOICES; i++) {
        EngineCommand c = {.type = ENGINE_TONE_ON, .id = i, .kind = WAVE_TRIANGLE, .value = 55.0f + (float)i};
        engineSend(&engine, ENGINE_FROM_APP, &c);
    }
    double start = seconds();
    for (int i = 0; i < 1000; i++)
        engineRender(&engine, out, 480);
    printf("a 10 ms buffer with 32 triangle voices: %.0f us\n", (seconds() - start) * 1e6 / 1000);
    static PitchWork work;
    static float x[PITCH_WINDOW];
    for (int i = 0; i < PITCH_WINDOW; i++)
        x[i] = 0.3f * sinf(2 * (float)M_PI * 82.4f * (float)i / PITCH_RATE);
    start = seconds();
    float sum = 0;
    for (int i = 0; i < 100; i++)
        sum += pitchDetectNear(&work, x, 82.4f, 200).hz;
    printf("a pitch reading (one each 21 ms): %.0f us (%.2f Hz)\n", (seconds() - start) * 1e6 / 100, sum / 100);
    return 0;
}
