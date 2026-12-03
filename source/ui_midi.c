// SPDX-License-Identifier: MIT
// The MIDI tab: the midi folder's files on the left; on the right the song
// playing, where it is (a bar to tap), its buttons, its tempo, repeat, and
// its channels, each of which can be silenced.
#include <stdio.h>
#include <string.h>

#include "gm.h"
#include "lang.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"

#define LIST_X MARGIN
#define LIST_W 560
#define LIST_Y 88
#define LIST_HEAD 40
#define ROW_H 46
#define ROWS 11
#define SIDE_X (LIST_X + LIST_W + 32)
#define SIDE_W (GFX_WIDTH - MARGIN - SIDE_X)
#define BAR_Y 176
#define BUTTONS_Y 246
#define BUTTON_H 56
#define STEP_Y 316
#define ROW_STEP (STEPPER_H + 10)
#define CHIP_W 62
#define CHIP_H 40
#define CHIP_GAP 8
#define PAGE_R 22

static void formatTime(uint64_t us, char *out, size_t size)
{
    unsigned s = (unsigned)(us / 1000000u);
    snprintf(out, size, "%u:%02u", s / 60, s % 60);
}

static void drawRow(const App *app, int file, int y)
{
    char name[MIDI_NAME_MAX];
    bool picked = file == app->midi_cursor, open = file == app->midi_open;
    if (picked)
        uiPanelHighlight(LIST_X + 6, y, LIST_W - 12, ROW_H - 6);
    midiListShownName(app->midi_files.names[file], name, sizeof(name));
    int text_x = LIST_X + 22;
    if (open) {  // The one playing: a triangle, or two bars if paused.
        if (app->midi_playing)
            gfxTriangle((float)text_x, (float)y + 11, (float)text_x, (float)y + 31, (float)text_x + 16, (float)y + 21,
                        COLOR_ACCENT);
        else {
            gfxFillRect(text_x, y + 12, 5, 18, COLOR_ACCENT);
            gfxFillRect(text_x + 10, y + 12, 5, 18, COLOR_ACCENT);
        }
    }
    fontDrawClipped(picked || open ? FONT_BOLD : FONT_REGULAR, 20, text_x + 28, y + 9, LIST_W - 80, name,
                    open ? COLOR_ACCENT : COLOR_TEXT);
    uiHitAdd(LIST_X + 6, y, LIST_W - 12, ROW_H - 6, HIT_MIDI_FILE, file);
}

static void drawEmpty(const App *app, int y)
{
    char folder[CONFIG_FOLDER_MAX + 8];
    appMidiFolder(app, folder, sizeof(folder));
    fontDrawClipped(FONT_BOLD, 20, LIST_X + 22, y, LIST_W - 44, T("No MIDI files yet."), COLOR_TEXT);
    fontDrawClipped(FONT_REGULAR, 18, LIST_X + 22, y + 36, LIST_W - 44, T("Put .mid files in this folder on the card:"),
                    COLOR_DIM);
    fontDrawClipped(FONT_BOLD, 17, LIST_X + 22, y + 66, LIST_W - 44, folder, COLOR_ACCENT);
    fontDrawClipped(FONT_REGULAR, 18, LIST_X + 22, y + 102, LIST_W - 44, T("Names in plain letters (A-Z, 0-9):"),
                    COLOR_DIM);
    fontDrawClipped(FONT_REGULAR, 18, LIST_X + 22, y + 128, LIST_W - 44, T("the console hides names with accents."),
                    COLOR_DIM);
}

static void drawList(const App *app)
{
    const MidiList *list = &app->midi_files;
    int h = LIST_HEAD + ROWS * ROW_H + 8;
    gfxFillRoundRect(LIST_X, LIST_Y, LIST_W, h, 16, COLOR_SURFACE);
    if (app->midi_focus == MIDI_TAB_FILES)
        uiFocusRing(LIST_X, LIST_Y, LIST_W, h, 16);
    char head[64];
    snprintf(head, sizeof(head), list->more ? "%d+" : "%d", list->count);
    fontDraw(FONT_BOLD, 20, LIST_X + 22, LIST_Y + 12, T("MIDI files"), COLOR_TEXT);
    fontDraw(FONT_REGULAR, 18, LIST_X + LIST_W - 22 - fontTextWidth(FONT_REGULAR, 18, head), LIST_Y + 13, head,
             COLOR_FAINT);
    if (list->count == 0) {
        drawEmpty(app, LIST_Y + LIST_HEAD + 16);
        return;
    }
    int top = app->midi_cursor < ROWS ? 0 : app->midi_cursor - ROWS + 1;
    for (int i = 0; i < ROWS && top + i < list->count; i++)
        drawRow(app, top + i, LIST_Y + LIST_HEAD + i * ROW_H);
    if (list->count > ROWS) {  // A page up and down, by touch.
        int cx = LIST_X + LIST_W - 40;
        if (top > 0)
            uiRoundButton((float)cx, (float)LIST_Y + LIST_HEAD + PAGE_R, PAGE_R, "^", HIT_MIDI_PAGE, -1);
        if (top + ROWS < list->count)
            uiRoundButton((float)cx, (float)LIST_Y + h - PAGE_R - 10, PAGE_R, "v", HIT_MIDI_PAGE, 1);
    }
}

static void drawTitle(const App *app, const MidiSong *song)
{
    char name[MIDI_NAME_MAX], info[96], length[16];
    if (song->title[0])
        snprintf(name, sizeof(name), "%s", song->title);
    else
        midiListShownName(app->midi_files.names[app->midi_open >= 0 ? app->midi_open : 0], name, sizeof(name));
    fontDrawClipped(FONT_BOLD, 28, SIDE_X, LIST_Y + 4, SIDE_W, name, COLOR_TEXT);
    formatTime(song->length_us, length, sizeof(length));
    int channels = __builtin_popcount(song->channels);
    snprintf(info, sizeof(info), T("%s  ·  %d bpm  ·  %d channels"), length, song->bpm, channels);
    fontDrawClipped(FONT_REGULAR, 18, SIDE_X, LIST_Y + 46, SIDE_W, info, COLOR_DIM);
}

static void drawPosition(const App *app, const MidiSong *song)
{
    char now[16], end[16];
    uint64_t at = appMidiPosition(app);
    formatTime(at, now, sizeof(now));
    formatTime(song->length_us, end, sizeof(end));
    gfxFillRoundRect(SIDE_X, BAR_Y, SIDE_W, STEPPER_H, 12, COLOR_SURFACE);
    if (app->midi_focus == MIDI_TAB_POSITION)
        uiFocusRing(SIDE_X, BAR_Y, SIDE_W, STEPPER_H, 12);
    float cy = (float)BAR_Y + STEPPER_H / 2.0f;
    int now_w = fontTextWidth(FONT_BOLD, 18, "00:00"), track_x = SIDE_X + 20 + now_w + 14;
    int track_w = SIDE_W - 2 * (20 + now_w + 14);
    fontDrawMiddle(FONT_BOLD, 18, SIDE_X + 20, cy, now, COLOR_TEXT);
    fontDrawMiddle(FONT_REGULAR, 18, SIDE_X + SIDE_W - 20 - fontTextWidth(FONT_REGULAR, 18, end), cy, end, COLOR_DIM);
    gfxFillRoundRect(track_x, (int)cy - 4, track_w, 8, 4, COLOR_SURFACE_HI);
    int filled = song->length_us ? (int)((double)track_w * (double)at / (double)song->length_us) : 0;
    if (filled > 0)
        gfxFillRoundRect(track_x, (int)cy - 4, filled, 8, 4, COLOR_ACCENT);
    gfxFillCircle(track_x + filled, (int)cy, 10, COLOR_TEXT);
    // Taps on the track jump there: ten targets, each its tenth of the song.
    for (int i = 0; i < 10; i++)
        uiHitAdd(track_x + track_w * i / 10, BAR_Y, track_w / 10 + 1, STEPPER_H, HIT_MIDI_SEEK, i * 100 + 50);
}

static void drawButtons(const App *app)
{
    int w = (SIDE_W - 2 * 64 - 3 * 12) / 2, x = SIDE_X;
    uiRoundButton((float)x + 28, (float)BUTTONS_Y + BUTTON_H / 2.0f, 26, "<", HIT_MIDI_SKIP, -10);
    x += 64 + 12;
    uiBigButton(x, BUTTONS_Y, w, BUTTON_H, "Y", T("From the start"), false, HIT_MIDI_RESTART, 0);
    x += w + 12;
    uiBigButton(x, BUTTONS_Y, w, BUTTON_H, "A", app->midi_playing ? T("Pause") : T("Play"), true, HIT_MIDI_PLAY, 0);
    x += w + 12;
    uiRoundButton((float)x + 34, (float)BUTTONS_Y + BUTTON_H / 2.0f, 26, ">", HIT_MIDI_SKIP, 10);
}

static void drawChannels(const App *app, const MidiSong *song, int y)
{
    bool focused = app->midi_focus == MIDI_TAB_CHANNELS;
    int used = __builtin_popcount(song->channels), rows = (used + 7) / 8;
    int h = 34 + rows * (CHIP_H + CHIP_GAP) + 30;
    gfxFillRoundRect(SIDE_X, y, SIDE_W, h, 12, COLOR_SURFACE);
    if (focused)
        uiFocusRing(SIDE_X, y, SIDE_W, h, 12);
    fontDrawClipped(FONT_REGULAR, 18, SIDE_X + 16, y + 8, SIDE_W - 32, T("Channels: a tap silences one, or brings it back"),
                    COLOR_DIM);
    int n = 0;
    for (int c = 0; c < MIDI_CHANNELS; c++) {
        if (!(song->channels >> c & 1u))
            continue;
        int cx = SIDE_X + 16 + (n % 8) * (CHIP_W + CHIP_GAP), cy = y + 36 + (n / 8) * (CHIP_H + CHIP_GAP);
        bool muted = app->midi_muted >> c & 1u, picked = focused && c == app->midi_channel;
        char number[8];
        snprintf(number, sizeof(number), "%d", c + 1);
        gfxFillRoundRect(cx, cy, CHIP_W, CHIP_H, 10, picked ? COLOR_TEXT : muted ? COLOR_SURFACE_HI : COLOR_ACCENT);
        fontDrawCentered(FONT_BOLD, 19, (float)cx + CHIP_W / 2.0f, (float)cy + CHIP_H / 2.0f, number,
                         muted ? COLOR_FAINT : COLOR_BG);
        if (muted)
            gfxLine((float)cx + 10, (float)cy + CHIP_H - 10, (float)cx + CHIP_W - 10, (float)cy + 10, 2, COLOR_FAINT);
        uiHitAdd(cx, cy, CHIP_W, CHIP_H, HIT_MIDI_CHANNEL, c);
        n++;
    }
    int c = app->midi_channel;
    char about[96];
    const char *what = c == MIDI_DRUM_CHANNEL ? T("Drums") : T(gmProgramGroup(song->programs[c]));
    snprintf(about, sizeof(about), app->midi_muted >> c & 1u ? T("Channel %d: %s (silent)") : T("Channel %d: %s"), c + 1,
             what);
    fontDrawClipped(FONT_REGULAR, 17, SIDE_X + 16, y + h - 28, SIDE_W - 32, about, COLOR_DIM);
}

static void drawSong(const App *app, const MidiSong *song)
{
    char text[48];
    drawTitle(app, song);
    drawPosition(app, song);
    drawButtons(app);
    int y = STEP_Y;
    snprintf(text, sizeof(text), "%d%%  ·  %d bpm", app->config.midi_speed,
             (song->bpm * app->config.midi_speed + 50) / 100);
    uiStepper(app->midi_focus == MIDI_TAB_SPEED, SIDE_X, y, SIDE_W, "", T("Tempo"), text, HIT_MIDI_SPEED, 1);
    y += ROW_STEP;
    uiStepper(app->midi_focus == MIDI_TAB_LOOP, SIDE_X, y, SIDE_W, "X", T("Repeat"),
              app->config.midi_loop ? T("On") : T("Off"), HIT_MIDI_LOOP, 1);
    drawChannels(app, song, y + ROW_STEP);
}

void uiDrawMidi(const App *app)
{
    drawList(app);
    const MidiSong *song = appMidiSong(app);
    if (song) {
        drawSong(app, song);
        return;
    }
    fontDrawClipped(FONT_BOLD, 24, SIDE_X, LIST_Y + 8, SIDE_W, T("Nothing playing"), COLOR_TEXT);
    fontDrawClipped(FONT_REGULAR, 18, SIDE_X, LIST_Y + 50, SIDE_W, T("Choose a file: it plays with KaiJam's own"),
                    COLOR_DIM);
    fontDrawClipped(FONT_REGULAR, 18, SIDE_X, LIST_Y + 76, SIDE_W, T("instruments, made without recordings."),
                    COLOR_DIM);
    fontDrawClipped(FONT_REGULAR, 18, SIDE_X, LIST_Y + 120, SIDE_W, T("It keeps playing in the other tabs."),
                    COLOR_DIM);
}
