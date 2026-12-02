// SPDX-License-Identifier: MIT
// Saved setups: a panel as Settings' pages, with a Back pill, "Save the
// current one" first, then each setup's name and what it is; under them the
// picked one's actions, each with its button.
#include <stdio.h>

#include "lang.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"

#define PANEL_W 760
#define HEAD_H 76
#define ROW_H 48
#define VISIBLE 8    // Rows shown at once; the list scrolls past them.
#define FOOT_H 84
#define PAD 32
#define CHIP_H 44
#define CHIP_GAP 10

static int backPill(int x, int y)
{
    const char *label = T("Back");
    int w = fontTextWidth(FONT_BOLD, 17, label) + 44;
    float mid = (float)y + 15.0f;
    gfxFillRoundRect(x, y, w, 30, 15, COLOR_SURFACE_HI);
    gfxTriangle((float)x + 12.0f, mid, (float)x + 21.0f, mid - 6.5f, (float)x + 21.0f, mid + 6.5f, COLOR_TEXT);
    fontDrawMiddle(FONT_BOLD, 17, x + 28, mid, label, COLOR_TEXT);
    uiHitAdd(x - 8, y - 10, w + 16, 50, HIT_SETUP_ACTION, SETUPS_BACK);
    return w;
}

static void drawRow(const App *app, int row, int x, int y)
{
    bool picked = app->setups_cursor == row;
    int w = PANEL_W - 32, h = ROW_H - 6, right = x + PANEL_W - PAD;
    if (picked)
        uiPanelHighlight(x + 16, y, w, h);
    uiHitAdd(x + 16, y, w, h, HIT_SETUP_ROW, row);
    FontFace face = picked ? FONT_BOLD : FONT_REGULAR;
    if (row == 0) {
        fontDrawClipped(face, 21, x + PAD, y + 8, w - 2 * PAD, T("Save the current one"), COLOR_ACCENT);
        return;
    }
    const Setup *s = &app->setups.items[row - 1];
    char value[96];
    if (app->setups_armed == row - 1)
        snprintf(value, sizeof(value), "%s", T("X again takes it out"));
    else
        setupSummary(s, value, sizeof(value));
    int value_w = fontTextWidth(FONT_BOLD, 19, value);
    value_w = value_w > 300 ? 300 : value_w;
    Color color = app->setups_armed == row - 1 ? COLOR_ERROR : COLOR_DIM;
    fontDrawClipped(FONT_BOLD, 19, right - value_w, y + 10, value_w + 1, value, color);
    fontDrawClipped(face, 21, x + PAD, y + 8, right - value_w - 24 - x - PAD, s->name, COLOR_TEXT);
}

// The picked setup's actions, as chips with their buttons.
static void drawActions(int x, int y)
{
    static const struct {
        const char *key, *label;
        SetupsAction action;
    } ACTIONS[] = {{"A", N_("Load"), SETUPS_CHOOSE},   {"Y", N_("Rename"), SETUPS_RENAME},
                   {"X", N_("Take out"), SETUPS_TAKE_OUT}, {"L", N_("Up"), SETUPS_UP},
                   {"R", N_("Down"), SETUPS_DOWN}};
    const int count = (int)(sizeof(ACTIONS) / sizeof(ACTIONS[0]));
    int chip_w = (PANEL_W - 2 * PAD - (count - 1) * CHIP_GAP) / count;
    for (int i = 0; i < count; i++) {
        int cx = x + PAD + i * (chip_w + CHIP_GAP);
        gfxFillRoundRect(cx, y, chip_w, CHIP_H, CHIP_H / 2, COLOR_SURFACE_HI);
        int key_w = uiButtonWidth(ACTIONS[i].key) + 8, text_w = fontTextWidth(FONT_BOLD, 17, T(ACTIONS[i].label));
        int most = chip_w - key_w - 20;
        text_w = text_w > most ? most : text_w;
        int at = cx + (chip_w - key_w - text_w) / 2;
        float mid = (float)y + CHIP_H / 2.0f;
        uiDrawButton(at, mid, ACTIONS[i].key, COLOR_SURFACE, COLOR_TEXT);
        fontDrawClipped(FONT_BOLD, 17, at + key_w, (int)mid - 12, text_w + 1, T(ACTIONS[i].label), COLOR_TEXT);
        uiHitAdd(cx, y, chip_w, CHIP_H, HIT_SETUP_ACTION, ACTIONS[i].action);
    }
}

void uiDrawSetups(const App *app)
{
    int rows = app->setups.count + 1, shown = rows < VISIBLE ? rows : VISIBLE;
    int top = app->setups_cursor < VISIBLE ? 0 : app->setups_cursor - VISIBLE + 1;
    int h = HEAD_H + VISIBLE * ROW_H + FOOT_H, x = (GFX_WIDTH - PANEL_W) / 2, y = (GFX_HEIGHT - h) / 2;
    uiPanelBackdrop(x, y, PANEL_W, h);
    int back_w = backPill(x + PAD - 6, y + 22);
    fontDraw(FONT_BOLD, 22, x + PAD + back_w + 14, y + 24, T("Saved setups"), COLOR_TEXT);
    char count[32];
    snprintf(count, sizeof(count), "%d / %d", app->setups.count, SETUPS_MAX);
    fontDraw(FONT_REGULAR, 16, x + PANEL_W - PAD - fontTextWidth(FONT_REGULAR, 16, count), y + 30, count, COLOR_FAINT);
    for (int i = 0; i < shown; i++)
        drawRow(app, top + i, x, y + HEAD_H + i * ROW_H);
    if (app->setups.count == 0)
        fontDrawClipped(FONT_REGULAR, 17, x + PAD, y + HEAD_H + ROW_H + 12, PANEL_W - 2 * PAD,
                        T("Saves the tempo, the time signature, its accents and the subdivision."), COLOR_DIM);
    if (app->setups_cursor > 0)
        drawActions(x, y + h - FOOT_H + 16);
}
