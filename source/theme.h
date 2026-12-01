// Accent colors: a few presets. (From KaiRadio.)
#pragma once

#include <stdint.h>

#define THEME_ACCENT_COUNT 6

const char *themeAccentName(int accent);
// The accent color (0xAABBGGRR); KaiJam's violet if it's out of range.
uint32_t themeAccentColor(int accent);
