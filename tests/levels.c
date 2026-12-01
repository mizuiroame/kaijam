// The level of every note, with every sound, as the engine gives it: alone,
// and reached from another note while it plays. A table, to look for notes
// that aren't heard. (make levels)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

#define SECOND ENGINE_RATE

static Engine g_engine;
static int16_t g_out[2 * SECOND * 2];

static void send(EngineCommand c)
{
    engineSend(&g_engine, ENGINE_FROM_APP, &c);
}

static void render(int frames)
{
    for (int at = 0; at < frames; at += 480)
        engineRender(&g_engine, g_out + at * 2, 480);
}

static double levelDb(int from, int count)
{
    double power = 0;
    for (int i = from; i < from + count; i++)
        power += (double)g_out[i * 2] * g_out[i * 2];
    return power > 0 ? 10 * log10(power / count) - 20 * log10(32768) : -120;
}

static double hz(int note)
{
    return 440 * pow(2, (note - 69) / 12.0);
}

static int autoWave(int note)
{
    (void)note;
    return WAVE_BLEND;
}

static void start(void)
{
    engineInit(&g_engine);
    send((EngineCommand){.type = ENGINE_CLICK_VOLUME, .value = 0.8f});
    send((EngineCommand){.type = ENGINE_TONE_VOLUME, .value = 0.7f});
    render(SECOND);
}

static void play(int wave, int note)
{
    send((EngineCommand){.type = ENGINE_TONE_ON, .id = 1, .kind = wave, .value = (float)hz(note)});
}

int main(int argc, char **argv)
{
    printf("note  pure  soft  fork  full | automatic: alone, up from the note below, down from the one above, "
           "from E2, after stopping\n");
    int first = argc > 2 ? atoi(argv[1]) : 21, last = argc > 2 ? atoi(argv[2]) : 108;
    for (int note = first; note <= last; note++) {
        printf("%3d %7.1f Hz", note, hz(note));
        for (int wave = 0; wave < WAVE_COUNT; wave++) {
            start();
            play(wave, note);
            render(SECOND);
            printf(" %6.1f", levelDb(SECOND / 2, SECOND / 2));
        }
        const int from[] = {0, note - 1, note + 1, 40};
        for (int i = 0; i < 4; i++) {
            start();
            if (from[i]) {
                play(autoWave(from[i]), from[i]);
                render(SECOND / 5);
            }
            play(autoWave(note), note);
            render(SECOND);
            printf(" %s%6.1f", i ? "" : "|", levelDb(SECOND / 2, SECOND / 2));
        }
        start();
        play(autoWave(40), 40);
        render(SECOND);
        send((EngineCommand){.type = ENGINE_TONE_OFF, .id = 1});
        render(480);
        play(autoWave(note), note);
        render(SECOND);
        printf(" %6.1f\n", levelDb(SECOND / 2, SECOND / 2));
    }
    return 0;
}
