// Host stand-ins for the sound output, the live input and the microphone.
#pragma once

#include <stdbool.h>

#include "mic.h"
#include "playclock.h"
#include "updatefetch.h"

extern MicStatus g_stub_mic;     // What micStatus says.
extern bool g_stub_mic_fails;    // micOpen fails.
extern int g_stub_mic_opens, g_stub_mic_closes;
extern PlayClock g_stub_clock;
extern int g_stub_buffer;

// The update check's state, as the preview sets it (updatefetch.h on the PC).
extern UpdateStatus g_stub_update;
void stubUpdateSet(UpdateState state, UpdatePlace place, const char *tag, const char *error);
