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
    if (c->trainer_on)
        return c->mute_on ? PRACTICE_BOTH : PRACTICE_TRAINER;
    return c->mute_on ? PRACTICE_MUTED : PRACTICE_OFF;
}

static void setMode(Config *c, PracticeMode mode)
{
    c->trainer_on = mode == PRACTICE_TRAINER || mode == PRACTICE_BOTH;
    c->mute_on = mode == PRACTICE_MUTED || mode == PRACTICE_BOTH;
}

void practiceStepMode(Config *c, int delta)
{
    int mode = ((int)practiceMode(c) + delta % PRACTICE_MODES + PRACTICE_MODES) % PRACTICE_MODES;
    setMode(c, (PracticeMode)mode);
}

const char *practiceModeName(int mode)
{
    static const char *const NAMES[PRACTICE_MODES] = {N_("Off"), N_("Speed trainer"), N_("Silent bars"),
                                                         N_("Both")};
    return mode >= 0 && mode < PRACTICE_MODES ? T(NAMES[mode]) : "";
}

MetroPractice practiceOf(const Config *c)
{
    return (MetroPractice){.to = c->trainer_on ? c->trainer_to : 0, .step = c->trainer_step, .every = c->trainer_every,
                           .play = c->mute_play, .mute = c->mute_on ? c->mute_bars : 0, .count_in = c->count_in};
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
    case SETTING_MUTE: c->mute_on = !c->mute_on; break;
    case SETTING_COUNT_IN: c->count_in = !c->count_in; break;
    case SETTING_MUTE_PLAY: c->mute_play = clamp(c->mute_play + delta, 1, PRACTICE_BARS_MAX); break;
    case SETTING_MUTE_SILENT: c->mute_bars = clamp(c->mute_bars + delta, 1, PRACTICE_BARS_MAX); break;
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
    case SETTING_MUTE: snprintf(out, size, "%s", c->mute_on ? T("On") : T("Off")); break;
    case SETTING_MUTE_PLAY: snprintf(out, size, "%d", c->mute_play); break;
    case SETTING_MUTE_SILENT: snprintf(out, size, "%d", c->mute_bars); break;
    case SETTING_COUNT_IN: snprintf(out, size, "%s", c->count_in ? T("One bar") : T("Off")); break;
    default: out[0] = '\0'; break;
    }
}

int practiceCross(const Config *c)
{
    return metroCrossFits(c->cross, c->beats) ? c->cross : 0;
}

// The choices: a subdivision (1 to METRO_SUBDIVISION_MAX) or minus a polyrhythm.
static int subdivisionChoices(const Config *c, int out[METRO_SUBDIVISION_MAX + METRO_CROSS_MAX])
{
    int n = 0;
    for (int s = 1; s <= METRO_SUBDIVISION_MAX; s++)
        out[n++] = s;
    for (int x = 2; x <= METRO_CROSS_MAX; x++)
        if (metroCrossFits(x, c->beats))
            out[n++] = -x;
    return n;
}

void practiceStepSubdivision(Config *c, int delta)
{
    int choices[METRO_SUBDIVISION_MAX + METRO_CROSS_MAX];
    int n = subdivisionChoices(c, choices), cross = practiceCross(c), at = 0;
    for (int i = 0; i < n; i++)
        if (choices[i] == (cross ? -cross : c->subdivision))
            at = i;
    int next = choices[((at + delta) % n + n) % n];
    if (next < 0) {
        c->cross = -next;
        return;
    }
    c->cross = 0;
    c->subdivision = next;
}

void practiceSubdivisionName(const Config *c, char *out, size_t size)
{
    static const char *const NAMES[METRO_SUBDIVISION_MAX] = {N_("Beats only"), N_("In 2"), N_("In 3 (triplets)"),
                                                             N_("In 4")};
    int cross = practiceCross(c), s = c->subdivision;
    if (cross)
        snprintf(out, size, T("Polyrhythm %d:%d"), cross, c->beats);
    else
        snprintf(out, size, "%s", s >= 1 && s <= METRO_SUBDIVISION_MAX ? T(NAMES[s - 1]) : "");
}
