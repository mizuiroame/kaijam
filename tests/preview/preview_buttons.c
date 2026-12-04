// Every touch target that changes something must have a way by buttons too
// (the owner found a MIDI list that only touch could change). From the same
// screen, some presses must do what the tap did: everything the tap changed
// ends as the tap left it. The way is searched, not listed per control:
//   a shortcut (A, B, X, Y, L, R, -, +, ZL, ZR) pressed up to 5 times, or
//   [B], then up or down k times, then left or right m times, then A or not.
// Each try runs in a child process, so the app stays as it is. It runs in
// the English pass only: the buttons don't change with the language.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "buttons.h"
#include "preview.h"

#define SHORTCUT_TIMES 5
#define CACHE_MAX 8192

static const int LIMITS[] = {2, 6, 16};  // Presses of each arrow, searched in widening rounds.
static uint64_t g_seen[CACHE_MAX];
static int g_seen_count, g_found;
static const Snapshot *g_before, *g_goal;

Snapshot *tapResult(void)
{
    static Snapshot *shared;
    if (!shared) {
        shared = mmap(NULL, sizeof(Snapshot), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        if (shared == MAP_FAILED) {
            perror("mmap");
            exit(1);
        }
    }
    return shared;
}

int buttonPathsFound(void)
{
    return g_found;
}

// What a tap changes, a button can't be asked to land on exactly.
static bool noPathNeeded(const HitRegion *r)
{
    switch (r->kind) {
    case HIT_NOTICE: return true;     // A notice goes by itself.
    case HIT_MIDI_SEEK: return true;  // L and R go 10 s, and left and right on the bar 5 s: near, not to the spot.
    default: return false;
    }
}

// Each screen's controls and ring, with the target: searched once.
static bool seenBefore(const HitRegion *r)
{
    const App *a = &g_app;
    const int parts[] = {(int)a->view,       (int)a->overlay,   a->settings_page, (int)a->metro_focus,
                         (int)a->tones_focus, (int)a->midi_focus, (int)a->piano_focus, (int)a->pads_focus,
                         (int)r->kind,        r->arg,            a->overlay == OVERLAY_NONE ? 0 : a->menu_cursor};
    uint64_t key = 14695981039346656037ull;
    for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++)
        key = (key ^ (uint64_t)(uint32_t)parts[i]) * 1099511628211ull;
    for (int i = 0; i < g_seen_count; i++)
        if (g_seen[i] == key)
            return true;
    if (g_seen_count < CACHE_MAX)
        g_seen[g_seen_count++] = key;
    return false;
}

// Everything the tap changed is as the tap left it now.
static bool reached(void)
{
    Snapshot now = snapshot(&g_app);
    const unsigned char *s = (const unsigned char *)g_before, *g = (const unsigned char *)g_goal;
    const unsigned char *n = (const unsigned char *)&now;
    bool changed = false;
    for (size_t i = 0; i < sizeof(Snapshot); i++) {
        if (g[i] == s[i])
            continue;
        if (n[i] != g[i])
            return false;
        changed = true;
    }
    return changed;
}

static bool succeeded(pid_t pid)
{
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool pressedTimes(uint64_t button, int times)
{
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        for (int i = 0; i < times; i++)
            press(button);
        _exit(reached() ? 0 : 1);
    }
    return succeeded(pid);
}

// [pre], nav k times, then adj up to limit times; after each, as it is or with A.
static bool walked(uint64_t pre, uint64_t nav, int k, uint64_t adj, int limit)
{
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        if (pre)
            press(pre);
        for (int i = 0; i < k; i++)
            press(nav);
        for (int m = adj ? 1 : 0; m <= (adj ? limit : 0); m++) {
            if (m > 0)
                press(adj);
            if ((m > 0 || k > 0 || pre) && reached())
                _exit(0);
            if (pressedTimes(HidNpadButton_A, 1))
                _exit(0);
        }
        _exit(1);
    }
    return succeeded(pid);
}

static bool walks(int limit)
{
    static const uint64_t PRE[] = {0, HidNpadButton_B}, ADJ[] = {0, HidNpadButton_Right, HidNpadButton_Left};
    for (size_t p = 0; p < 2; p++)
        for (int k = 0; k <= limit; k++)
            for (int way = 0; way < (k ? 2 : 1); way++)
                for (size_t a = 0; a < 3; a++)
                    if (walked(PRE[p], way ? HidNpadButton_Up : HidNpadButton_Down, k, ADJ[a], limit))
                        return true;
    return false;
}

static bool shortcuts(void)
{
    static const uint64_t KEYS[] = {HidNpadButton_X, HidNpadButton_Y, HidNpadButton_L,     HidNpadButton_R,
                                    HidNpadButton_B, HidNpadButton_Minus, HidNpadButton_Plus, HidNpadButton_ZL,
                                    HidNpadButton_ZR};
    for (size_t i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++)
        for (int times = 1; times <= SHORTCUT_TIMES; times++)
            if (pressedTimes(KEYS[i], times))
                return true;
    return false;
}

static bool search(void)
{
    if (walks(LIMITS[0]) || shortcuts())
        return true;
    for (size_t i = 1; i < sizeof(LIMITS) / sizeof(LIMITS[0]); i++)
        if (walks(LIMITS[i]))
            return true;
    return false;
}

void checkButtonPath(const char *name, const HitRegion *r, const Snapshot *before, const Snapshot *after)
{
    if (getenv("KAI_LANG_FILE") || noPathNeeded(r) || seenBefore(r))
        return;
    Snapshot goal = *after;  // The shared one is the next tap's.
    g_before = before;
    g_goal = &goal;
    if (search()) {
        g_found++;
        return;
    }
    char what[128];
    snprintf(what, sizeof(what), "a tap on kind %d (%d) changes something no buttons do", r->kind, r->arg);
    problem("BUTTONS", name, what);
}
