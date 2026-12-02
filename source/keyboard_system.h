// SPDX-License-Identifier: MIT
// The console's own software keyboard (swkbd), as KaiPlayer uses it on
// Switch 2 (copied from KaiPlayer's keyboard_system.c, Latin keys only).
#pragma once

#include <stddef.h>

typedef enum {
    SYSTEM_KEYBOARD_OK,
    SYSTEM_KEYBOARD_CANCELLED,
    SYSTEM_KEYBOARD_UNAVAILABLE,
} SystemKeyboardResult;

// Shows the Latin keyboard and waits for it. On OK, out holds the text.
SystemKeyboardResult systemKeyboardInput(const char *title, const char *initial, char *out, size_t size,
                                         size_t max_length);
