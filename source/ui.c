// SPDX-License-Identifier: MIT
// The frame: header, tabs, the view, its panel, the help line and notices.
#include "ui.h"

#include <stdio.h>

#include "lang.h"
#include "settings.h"
#include "theme.h"
#include "ui_buttons.h"
#include "ui_common.h"
#include "ui_notice.h"
#include "util.h"

#define TAB_GAP 36
#define TAB_TEXT_MIDDLE 28.0f
#define HINT_GAP 9
#define BATTERY_LOW 15
#define COLOR_CHARGING COLOR_GOOD

static const char *const VIEW_NAMES[VIEW_COUNT] = {N_("Metronome"), N_("Tones"), N_("Tuner"), N_("Piano"),
                                                     N_("Pads"),      N_("MIDI")};

static void drawTabs(const App *app)
{
    int widths[VIEW_COUNT], total = 0;
    for (int i = 0; i < VIEW_COUNT; i++) {
        widths[i] = fontTextWidth((int)app->view == i ? FONT_BOLD : FONT_REGULAR, 20, T(VIEW_NAMES[i]));
        total += widths[i] + (i > 0 ? TAB_GAP : 0);
    }
    int x = (GFX_WIDTH - total) / 2;
    uiDrawButton(x - HINT_GAP - uiButtonWidth("ZL"), TAB_TEXT_MIDDLE, "ZL", COLOR_SURFACE_HI, COLOR_DIM);
    for (int i = 0; i < VIEW_COUNT; i++) {
        bool active = (int)app->view == i;
        fontDraw(active ? FONT_BOLD : FONT_REGULAR, 20, x, 18, T(VIEW_NAMES[i]), active ? COLOR_TEXT : COLOR_DIM);
        uiHitAdd(x - TAB_GAP / 2, 4, widths[i] + TAB_GAP, HEADER_H - 8, HIT_TAB, i);
        if (active)
            gfxFillRoundRect(x, 48, widths[i], 3, 1, COLOR_ACCENT);
        x += widths[i] + TAB_GAP;
    }
    uiDrawButton(x - TAB_GAP + HINT_GAP, TAB_TEXT_MIDDLE, "ZR", COLOR_SURFACE_HI, COLOR_DIM);
}

static void drawBattery(int x, int y, int percent, bool charging)
{
    Color fill = charging ? COLOR_CHARGING : percent <= BATTERY_LOW ? COLOR_ERROR : COLOR_TEXT;
    gfxFillRoundRect(x, y, 30, 16, 4, COLOR_DIM);
    gfxFillRoundRect(x + 2, y + 2, 26, 12, 3, COLOR_BG);
    gfxFillRoundRect(x + 31, y + 5, 3, 6, 1, COLOR_DIM);
    int inner = 22 * (percent < 0 ? 0 : percent > 100 ? 100 : percent) / 100;
    if (inner > 0)
        gfxFillRoundRect(x + 4, y + 4, inner, 8, 2, fill);
    if (charging) {  // A lightning bolt over the battery.
        float cx = (float)x + 15.0f, cy = (float)y + 8.0f;
        // Two halves that overlap in the middle, so no seam shows between them.
        gfxTriangle(cx + 2.0f, cy - 8.0f, cx - 5.0f, cy + 1.5f, cx + 1.5f, cy + 1.5f, COLOR_BG);
        gfxTriangle(cx - 2.0f, cy + 8.0f, cx + 5.0f, cy - 1.5f, cx - 1.5f, cy - 1.5f, COLOR_BG);
        gfxTriangle(cx + 1.5f, cy - 6.0f, cx - 3.5f, cy + 1.0f, cx + 1.0f, cy + 1.0f, COLOR_TEXT);
        gfxTriangle(cx - 1.5f, cy + 6.0f, cx + 3.5f, cy - 1.0f, cx - 1.0f, cy - 1.0f, COLOR_TEXT);
    }
}

static void drawStatus(const App *app)
{
    const SysInfo *sys = &app->sys;
    int x = GFX_WIDTH - MARGIN;
    if (sys->has_battery) {
        char percent[16];
        snprintf(percent, sizeof(percent), "%d%%", sys->battery_percent);
        x -= 34;
        drawBattery(x, 20, sys->battery_percent, sys->charging);
        x -= fontTextWidth(FONT_REGULAR, 17, percent) + 8;
        fontDraw(FONT_REGULAR, 17, x, 19, percent, sys->charging ? COLOR_CHARGING : COLOR_DIM);
        x -= 20;
    }
    if (sys->has_time) {
        char clock[16];
        utilFormatClock(clock, sizeof(clock), sys->hour, sys->minute, app->config.clock_24h);
        x -= fontTextWidth(FONT_BOLD, 18, clock);
        fontDraw(FONT_BOLD, 18, x, 18, clock, COLOR_TEXT);
    }
}

// Three bars and the title: the touch way into the + menu.
static void drawHeader(const App *app)
{
    for (int i = 0; i < 3; i++)
        gfxFillRoundRect(MARGIN, 22 + i * 7, 22, 3, 1, COLOR_ACCENT);
    int title_w = fontDraw(FONT_BOLD, 26, MARGIN + 36, 16, "KaiJam", COLOR_ACCENT);
    uiHitAdd(0, 0, MARGIN + 36 + title_w + 12, HEADER_H, HIT_MENU_BUTTON, 0);
    drawTabs(app);
    drawStatus(app);
}

static const char *overlayHelp(const App *app)
{
    switch (app->overlay) {
    case OVERLAY_MENU: return T("[A] choose  [B] close  [+] exit");
    case OVERLAY_EXIT: return T("[A] choose  [B] cancel  [+] exit");
    case OVERLAY_MIC: return T("[A] choose  [B] not now");
    case OVERLAY_SETUPS:
        return app->setups_cursor == 0 ? T("[^v] choose  [A] save  [B] back")
                                       : T("[^v] choose  [A] load  [Y] rename  [X] take out  [L][R] move  [B] back");
    case OVERLAY_SETTINGS:
        return app->settings_page == SETTINGS_PAGE_MAIN          ? T("[^v] choose  [>][A] open  [B] close")
               : app->settings_page == SETTINGS_PAGE_DIAGNOSTICS ? T("[^v] choose  [B] back")
               : app->settings_page == SETTINGS_PAGE_ABOUT       ? T("[^v] choose  [A] open  [B] back")
                                                                 : T("[^v] choose  [<>][A] change  [B] back");
    default: return T("[A][B] back");
    }
}

static const char *tunerHelp(const App *app)
{
    bool strings = appTuning(app).count > 0;
    if (!app->config.mic_asked)
        return strings ? T("[A] listen  [<>] change  [^v] next control  [X] instrument  [-] metronome  [ZL][ZR] tabs  [+] menu")
                       : T("[A] listen  [<>] instrument  [-] metronome  [ZL][ZR] tabs  [+] menu");
    if (app->mic_failed)
        return strings ? T("[A] try again  [<>] change  [^v] next control  [-] metronome  [ZL][ZR] tabs  [+] menu")
                       : T("[A] try again  [<>] instrument  [-] metronome  [ZL][ZR] tabs  [+] menu");
    return strings ? T("[A] freeze  [<>] change  [^v] next control  [X] instrument  [-] metronome  [ZL][ZR] tabs  [+] menu")
                   : T("[A] freeze  [<>] instrument  [-] metronome  [ZL][ZR] tabs  [+] menu");
}

static const char *midiHelp(const App *app)
{
    switch (app->midi_focus) {
    case MIDI_TAB_FILES:
        return appMidiSong(app) ? T("[A] play  [<>] file  [^v] next control  [Y] from the start  [L][R] 10 s  [+] menu")
                                : T("[A] play  [<>] file  [-] metronome  [ZL][ZR] tabs  [+] menu");
    case MIDI_TAB_CHANNELS:
        return T("[A] silence/hear  [<>] channel  [^v] next control  [B] files  [L][R] 10 s  [+] menu");
    default: return T("[A] play/pause  [<>] change  [^v] next control  [B] files  [Y] from the start  [L][R] 10 s  [+] menu");
    }
}

static const char *keysHelp(const App *app)
{
    if (app->view == VIEW_PADS)
        return app->pads_focus == PADS_PADS ? T("[A] play  [<>] pad  [^v] next control  [X] kit  [ZL][ZR] tabs  [+] menu")
                                            : T("[<>] change  [^v] next control  [X] kit  [ZL][ZR] tabs  [+] menu");
    return app->piano_focus == PIANO_KEYS
               ? T("[A] play  [<>] key  [^v] next control  [L][R] octave  [X] sound  [Y] sustain  [+] menu")
               : T("[<>] change  [^v] next control  [L][R] octave  [X] sound  [Y] sustain  [+] menu");
}

static const char *footerHelp(const App *app)
{
    if (app->overlay != OVERLAY_NONE)
        return overlayHelp(app);
    switch (app->view) {
    case VIEW_METRONOME:
        return app->metro_focus == METRO_ACCENTS
                   ? T("[<>] beat  [A] how loud  [^v] next control  [-] start/stop  [Y] tap  [B] tempo  [+] menu")
                   : T("[A] start/stop  [<>] change  [^v] next control  [L][R] 10 bpm  [Y] tap  [X] time signature  "
                       "[+] menu");
    case VIEW_TONES:
        return T("[A] play/stop  [<>] change  [^v] next control  [X] instrument  [Y] sound  [L][R] A4  [-] metronome  "
                 "[+] menu");
    case VIEW_MIDI: return midiHelp(app);
    case VIEW_PIANO:
    case VIEW_PADS: return keysHelp(app);
    default: return tunerHelp(app);
    }
}

void uiDraw(const App *app, uint64_t now_ns)
{
    uiHitReset();
    g_accent = themeAccentColor(app->config.accent);
    const uint32_t *background = backgroundPixels();
    if (background)
        gfxCopyFrame(background);
    else
        gfxClear(COLOR_BG);
    drawHeader(app);
    switch (app->view) {
    case VIEW_METRONOME: uiDrawMetronome(app, now_ns); break;
    case VIEW_TONES: uiDrawTones(app); break;
    case VIEW_MIDI: uiDrawMidi(app); break;
    case VIEW_PIANO: uiDrawPiano(app); break;
    case VIEW_PADS: uiDrawPads(app); break;
    default: uiDrawTuner(app); break;
    }
    uiDrawOverlay(app);
    uiDrawHelp(MARGIN, FOOTER_Y + 28.0f, GFX_WIDTH - 2 * MARGIN, footerHelp(app));
    uiDrawNotices(app->notice_views, app->notice_count);  // Last: over everything, and its tap first.
}
