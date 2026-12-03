// SPDX-License-Identifier: MIT
// KaiJam: a musician's app for Switch 2 homebrew (kaiHEN + libounce): a
// metronome, reference tones and a tuner for plucked strings.
#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "app.h"
#include "approot.h"
#include "audio_out.h"
#include "buttons.h"
#include "font.h"
#include "gfx.h"
#include "input.h"
#include "lang.h"
#include "liveinput.h"
#include "sysinfo.h"
#include "ui.h"
#include "ui_hit.h"

#define SCREEN_W 1280
#define SCREEN_H 720
#define PANEL_W 1920  // In case the touch panel reports its own resolution.

static Engine g_engine;
static Tuner g_tuner;
static App g_app;
// KaiJam's own files, next to its NRO (approot.h).
static char g_folder[APPROOT_PATH_MAX];

static uint64_t nowNs(void)
{
    return armTicksToNs(armGetSystemTick());
}

static void fillSound(void *context, int16_t *stereo, int frames)
{
    engineRender(context, stereo, frames);
}

static void readTouch(App *app, uint64_t now)
{
    static bool full_hd;  // Seen coordinates beyond 1280x720: scale them down.
    HidTouchScreenState state = {0};
    bool touching = hidGetTouchScreenStates(&state, 1) > 0 && state.count > 0;
    int x = touching ? (int)state.touches[0].x : 0, y = touching ? (int)state.touches[0].y : 0;
    full_hd |= x >= SCREEN_W || y >= SCREEN_H;
    if (full_hd) {
        x = x * SCREEN_W / PANEL_W;
        y = y * SCREEN_W / PANEL_W;
    }
    appHandleTouch(app, touching, x, y, now);
}

// Where the tempo's taps count now: the Tap button as it was drawn, and Y.
// It clicks with the metronome stopped, so the tap is heard.
static void setTapZone(const App *app)
{
    LiveZone zone = {0};
    if (app->view == VIEW_METRONOME && app->overlay == OVERLAY_NONE) {
        for (int i = 0; i < uiHitCount(); i++) {
            const HitRegion *r = uiHitAt(i);
            if (r->kind == HIT_TAP_TEMPO)
                zone = (LiveZone){r->x, r->y, r->w, r->h, HidNpadButton_Y};
        }
    }
    liveInputSetZone(&zone, !app->metro_on, app->config.click_sound);
    KeysLayout keys = appKeysLayout(app);  // The Piano's keys or the Pads, as drawn.
    liveInputSetKeys(&keys);
}

static void runLoop(App *app)
{
    PadState pad;
    padInitializeDefault(&pad);
    InputRepeat repeat;
    inputRepeatInit(&repeat, BUTTONS_REPEATING);
    bool awake = false;
    while (!app->quit && appletMainLoop()) {
        padUpdate(&pad);
        uint64_t now = nowNs();
        uint64_t pressed = inputRepeatUpdate(&repeat, padGetButtonsDown(&pad), padGetButtons(&pad), now);
        app->in_focus = appletGetFocusState() == AppletFocusState_InFocus;
        appHandleButtons(app, pressed, now);
        appKeysHeld(app, padGetButtons(&pad));
        readTouch(app, now);
        appUpdate(app, now);
        if (appSounding(app) != awake) {  // The console stays awake while it plays.
            awake = !awake;
            appletSetMediaPlaybackState(awake);
        }
        sysinfoGet(&app->sys, now);
        gfxBegin();
        uiDraw(app, now);
        gfxEnd();
        setTapZone(app);
    }
    if (awake)
        appletSetMediaPlaybackState(false);
}

// Shows why KaiJam can't start, on libnx's text console, until + is
// pressed, and writes it to error.txt in KaiJam's folder.
static void startupError(const char *message)
{
    char path[APPROOT_PATH_MAX + 16];
    snprintf(path, sizeof(path), "%s/error.txt", g_folder);
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "%s\n", message);
        fclose(f);
    }
    consoleInit(NULL);
    printf("\n  %s\n\n  Press + to exit.\n", message);
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus)
            break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

static void startApp(App *app)
{
    engineInit(&g_engine);
    tunerInit(&g_tuner);
    appInit(app, g_folder, &g_engine, &g_tuner);
    appStartLanguages(app);  // Before anything is said on screen.
    app->sound_ready = audioOutStart(fillSound, &g_engine, configBufferFrames(app->config.latency));
    if (!app->sound_ready)
        appNotify(app, NOTICE_ERROR, T("KaiJam could not start the audio output."), nowNs());
    app->live_taps = liveInputStart(&g_engine);
    if (app->config.background[0] &&
        !backgroundLoad(g_folder, app->config.background, app->config.background_blur))
        appNotify(app, NOTICE_ERROR, T("The background image couldn't be opened."), nowNs());
}

int main(int argc, char **argv)
{
    appRootFolder(argc > 0 ? argv[0] : NULL, "kaijam", g_folder, sizeof(g_folder));
    appRootMakeFolder(g_folder);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    hidInitializeTouchScreen();
    if (!gfxInit()) {
        startupError("KaiJam could not start drawing (the GPU or its window).");
        return 1;
    }
    if (!fontInit()) {
        gfxExit();
        startupError("KaiJam could not load its fonts.");
        return 1;
    }
    sysinfoInit();
    startApp(&g_app);
    // The only use of the network: netInit runs only now, on the update check's first need.
    appStartUpdates(&g_app, argc > 0 ? argv[0] : NULL);
    runLoop(&g_app);
    appStopUpdates();  // Its download cancelled, its thread joined.
    appExit(&g_app);  // The microphone first.
    liveInputStop();
    audioOutStop();
    appMidiFree(&g_app);  // The engine has stopped: no song is in use.
    sysinfoExit();
    fontExit();
    gfxExit();
    return 0;
}
