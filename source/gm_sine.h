// SPDX-License-Identifier: MIT
// The instruments' sine table (made by gmInit), for gm.c and gm_drums.c.
#pragma once

#include <stdint.h>

#define GM_SINE_BITS 12
#define GM_SINE_SIZE (1 << GM_SINE_BITS)

extern float g_gm_sine[GM_SINE_SIZE + 1];

// A whole turn is 2^32.
static inline float gmSine(uint32_t phase)
{
    uint32_t i = phase >> (32 - GM_SINE_BITS);
    float frac = (float)(phase & ((1u << (32 - GM_SINE_BITS)) - 1)) * (1.0f / (float)(1u << (32 - GM_SINE_BITS)));
    return g_gm_sine[i] + (g_gm_sine[i + 1] - g_gm_sine[i]) * frac;
}
