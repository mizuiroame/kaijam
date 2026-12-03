// The preview's state and helpers, shared by its files (preview.c has the
// first screens and flows; preview_*.c, those added since).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "app.h"
#include "settings.h"
#include "ui_hit.h"

#define CONFIG "/tmp/kaijam_preview"
#define MS 1000000ull

extern Engine g_engine;
extern Tuner g_tuner;
extern App g_app;
extern uint64_t g_now;

void problem(const char *kind, const char *name, const char *what);
void expect(bool ok, const char *what);
void draw(void);
// Draws a screen, checks its texts and every touch target, and writes it.
void render(const char *name);
// Taps the target of this kind and arg on a frame drawn now. False if there's none.
bool tap(HitKind kind, int arg);
void press(uint64_t buttons);
// ms pass, and the engine renders 10 ms of sound.
void frame(uint64_t ms);
void frames(int count);
// The same change by touch and by button.
void sameBoth(const char *what, HitKind kind, int arg, uint64_t button);
// After a touch puts the ring on it, right does what its right half does, and left its left half.
void arrows(const char *what, HitKind kind);
// Up and down only move the ring: they go all around and change nothing.
void ringOnly(const char *what, const void *focus, size_t size, int controls);
// Opens a Settings page by touch and checks each row by button and by touch.
void settingsPage(SettingRow opener, SettingsPage page, const char *name);
void renderNotice(const char *name);

// preview_settings.c
void settingsScenes(void);

// preview_practice.c
void previewPractice(void);

// preview_setups.c
void previewSetups(void);

// preview_drone.c
void previewDrone(void);

// preview_midi.c
void previewMidi(void);

// preview_keys.c
void previewKeys(void);
