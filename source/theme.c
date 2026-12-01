#include "theme.h"

#include "lang.h"

#define RGB(r, g, b) ((uint32_t)(0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r)))

static const char *const NAMES[THEME_ACCENT_COUNT] = {
    N_("Violet"), N_("Sky blue"), N_("Pink"), N_("Green"), N_("Orange"), N_("Red"),
};
static const uint32_t COLORS[THEME_ACCENT_COUNT] = {
    RGB(0xA7, 0x8B, 0xFA), RGB(0x4F, 0xC3, 0xF7), RGB(0xFF, 0x6B, 0x9A),
    RGB(0x3D, 0xD6, 0x8C), RGB(0xFF, 0x9F, 0x45), RGB(0xFF, 0x5C, 0x5C),
};

const char *themeAccentName(int accent)
{
    return accent >= 0 && accent < THEME_ACCENT_COUNT ? T(NAMES[accent]) : "";
}

uint32_t themeAccentColor(int accent)
{
    return COLORS[accent >= 0 && accent < THEME_ACCENT_COUNT ? accent : 0];
}
