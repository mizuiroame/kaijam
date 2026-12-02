// SPDX-License-Identifier: MIT
#include "practice.h"

#include <stdio.h>

#include "lang.h"

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

PracticeMode practiceMode(const Config *c)
{
    return c->trainer_on ? PRACTICE_TRAINER : PRACTICE_OFF;
}

static void setMode(Config *c, PracticeMode mode)
{
    c->trainer_on = mode == PRACTICE_TRAINER;
}

void practiceStepMode(Config *c, int delta)
{
    int mode = ((int)practiceMode(c) + delta % PRACTICE_MODES + PRACTICE_MODES) % PRACTICE_MODES;
    setMode(c, (PracticeMode)mode);
}

const char *practiceModeName(int mode)
{
    static const char *const NAMES[PRACTICE_MODES] = {N_("Off"), N_("Speed trainer")};
    return mode >= 0 && mode < PRACTICE_MODES ? T(NAMES[mode]) : "";
}

MetroPractice practiceOf(const Config *c)
{
    return (MetroPractice){.to = c->trainer_on ? c->trainer_to : 0, .step = c->trainer_step, .every = c->trainer_every};
}

void practiceChange(Config *c, SettingRow row, int delta)
{
    switch (row) {
    case SETTING_TRAINER: c->trainer_on = !c->trainer_on; break;
    case SETTING_TRAINER_TO:
        c->trainer_to = clamp(c->trainer_to + delta * PRACTICE_TO_STEP, METRO_BPM_MIN, METRO_BPM_MAX);
        break;
    case SETTING_TRAINER_STEP: c->trainer_step = clamp(c->trainer_step + delta, 1, PRACTICE_STEP_MAX); break;
    case SETTING_TRAINER_EVERY: c->trainer_every = clamp(c->trainer_every + delta, 1, PRACTICE_EVERY_MAX); break;
    default: break;
    }
}

void practiceValue(const Config *c, SettingRow row, char *out, size_t size)
{
    switch (row) {
    case SETTING_TRAINER: snprintf(out, size, "%s", c->trainer_on ? T("On") : T("Off")); break;
    case SETTING_TRAINER_TO: snprintf(out, size, "%d bpm", c->trainer_to); break;
    case SETTING_TRAINER_STEP: snprintf(out, size, "+%d bpm", c->trainer_step); break;
    case SETTING_TRAINER_EVERY:
        snprintf(out, size, c->trainer_every == 1 ? T("Every bar") : T("Every %d bars"), c->trainer_every);
        break;
    default: out[0] = '\0'; break;
    }
}
