#include "stubs.h"

#include <stdio.h>
#include <string.h>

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

void liveInputSetKeys(const KeysLayout *keys)
{
    (void)keys;
}

void liveInputHeld(uint64_t held[2])
{
    held[0] = held[1] = 0;
}

// The update check: no network on the PC. What it says is set by the preview.
UpdateStatus g_stub_update;

void updateFetchInit(const char *nro_path)
{
    memset(&g_stub_update, 0, sizeof(g_stub_update));
    g_stub_update.place = updatePlaceOf(nro_path);
}

static void stubUpdateState(UpdateState state)
{
    g_stub_update.state = state;
    g_stub_update.serial++;
}

bool updateFetchCheck(void)
{
    if (g_stub_update.state == UPDATE_CHECKING || g_stub_update.state == UPDATE_DOWNLOADING)
        return false;
    stubUpdateState(UPDATE_CHECKING);
    return true;
}

bool updateFetchInstall(void)
{
    if (g_stub_update.state != UPDATE_FOUND || g_stub_update.place != UPDATE_PLACE_LOOSE)
        return false;
    stubUpdateState(UPDATE_DOWNLOADING);
    return true;
}

void updateFetchStatus(UpdateStatus *out)
{
    *out = g_stub_update;
}

void updateFetchExit(void)
{
}

void stubUpdateSet(UpdateState state, UpdatePlace place, const char *tag, const char *error)
{
    g_stub_update.place = place;
    snprintf(g_stub_update.tag, sizeof(g_stub_update.tag), "%s", tag ? tag : "");
    snprintf(g_stub_update.error, sizeof(g_stub_update.error), "%s", error ? error : "");
    stubUpdateState(state);
}

SystemKeyboardResult g_stub_keyboard = SYSTEM_KEYBOARD_OK;
char g_stub_typed[64] = "Song";
int g_stub_keyboard_opens;

SystemKeyboardResult systemKeyboardInput(const char *title, const char *initial, char *out, size_t size,
                                         size_t max_length)
{
    (void)title;
    (void)initial;
    (void)max_length;
    g_stub_keyboard_opens++;
    if (g_stub_keyboard == SYSTEM_KEYBOARD_OK)
        snprintf(out, size, "%s", g_stub_typed);
    return g_stub_keyboard;
}
