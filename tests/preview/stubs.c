#include "stubs.h"

#include "audio_out.h"
#include "liveinput.h"

MicStatus g_stub_mic = {.step = ""};
bool g_stub_mic_fails;
int g_stub_mic_opens, g_stub_mic_closes;
PlayClock g_stub_clock = {.buffer = 480};
int g_stub_buffer = 480;

bool audioOutStart(AudioOutFill fill, void *context, int buffer_frames)
{
    (void)fill, (void)context;
    g_stub_buffer = buffer_frames;
    return true;
}

void audioOutStop(void)
{
}

void audioOutSetBuffer(int buffer_frames)
{
    g_stub_buffer = buffer_frames;
}

PlayClock audioOutClock(void)
{
    return g_stub_clock;
}

AudioOutStats audioOutStats(void)
{
    return (AudioOutStats){.gaps = 0, .slowest_us = 214, .buffer = (uint32_t)g_stub_buffer};
}

bool micOpen(Tuner *tuner)
{
    if (g_stub_mic_fails) {
        g_stub_mic = (MicStatus){.step = "initialize", .code = 0x1234};
        return false;
    }
    if (!g_stub_mic.open) {
        tunerInit(tuner);
        g_stub_mic_opens++;
    }
    g_stub_mic = (MicStatus){.open = true, .step = "", .written = 48000 * 12};
    return true;
}

void micClose(void)
{
    g_stub_mic_closes += g_stub_mic.open;
    g_stub_mic = (MicStatus){.step = ""};
}

MicStatus micStatus(void)
{
    return g_stub_mic;
}

bool liveInputStart(Engine *engine)
{
    (void)engine;
    return false;
}

void liveInputStop(void)
{
}

void liveInputSetZone(const LiveZone *zone, bool clicks, int click_kind)
{
    (void)zone, (void)clicks, (void)click_kind;
}

bool liveInputNextTap(uint64_t *ns)
{
    (void)ns;
    return false;
}

int liveInputMostFingers(void)
{
    return 3;
}
