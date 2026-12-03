// SPDX-License-Identifier: MIT
// A thread that reads the touch screen and the buttons every 4 ms, apart from
// the screen's frames: the tempo's taps click and count at once, and fingers
// on the Piano and the Pads play at once.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine.h"
#include "keys.h"
#include "livetap.h"

// False if it can't start: taps are then read with the screen's frames.
bool liveInputStart(Engine *engine);
void liveInputStop(void);
// Where taps count now (w 0 and no buttons: nowhere), and whether each one clicks, with which sound.
void liveInputSetZone(const LiveZone *zone, bool clicks, int click_kind);
// The app's thread: when the next tap was. False if there's none.
bool liveInputNextTap(uint64_t *ns);
int liveInputMostFingers(void);
// The Piano's keys or the Pads where the screen has them (kind KEYS_NONE: neither).
void liveInputSetKeys(const KeysLayout *keys);
// The notes the fingers hold now, as bits.
void liveInputHeld(uint64_t held[2]);
