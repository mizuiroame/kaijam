// The preview's Saved setups (+ menu): save, load, rename, move and take out,
// each by button and by touch, the keyboard cancelled or missing, and a full list.
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "lang.h"
#include "preview.h"
#include "stubs.h"

static void type(const char *text, SystemKeyboardResult result)
{
    snprintf(g_stub_typed, sizeof(g_stub_typed), "%s", text);
    g_stub_keyboard = result;
}

static bool onCard(void)
{
    SetupList kept;
    setupsLoad(&kept, CONFIG);
    return kept.count == g_app.setups.count &&
           memcmp(kept.items, g_app.setups.items, sizeof(Setup) * (size_t)kept.count) == 0;
}

static void saveFlow(void)
{
    press(HidNpadButton_Plus);
    press(HidNpadButton_Down);
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_SETUPS && g_app.setups_cursor == 0, "+, down, A opens Saved setups");
    render("setups_empty");
    g_app.config.bpm = 72;
    type("Ballad", SYSTEM_KEYBOARD_OK);
    press(HidNpadButton_A);
    expect(g_app.setups.count == 1 && !strcmp(g_app.setups.items[0].name, "Ballad") && onCard(),
           "A saves the current one with the name typed, on the card");
    expect(g_app.setups_cursor == 1, "and picks it");
    g_app.config.bpm = 150;
    g_app.config.beats = 7;
    g_app.config.beat_unit = 8;
    type("Fast one", SYSTEM_KEYBOARD_OK);
    expect(tap(HIT_SETUP_ROW, 0) && g_app.setups_cursor == 0 && g_app.setups.count == 1, "a tap picks the row");
    expect(tap(HIT_SETUP_ROW, 0) && g_app.setups.count == 2, "a tap on the picked one saves");
    type("never", SYSTEM_KEYBOARD_CANCELLED);
    g_app.setups_cursor = 0;
    press(HidNpadButton_A);
    expect(g_app.setups.count == 2, "cancelled: nothing saved");
    type("", SYSTEM_KEYBOARD_UNAVAILABLE);
    press(HidNpadButton_A);
    char want[32];
    snprintf(want, sizeof(want), T("Setup %d"), 3);
    expect(g_app.setups.count == 3 && !strcmp(g_app.setups.items[2].name, want) && g_app.notices.count > 0,
           "no keyboard: saved with a name of its own, and said");
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
    render("setups_list");
}

static void editFlow(void)
{
    g_app.setups_cursor = 2;  // "Fast one".
    press(HidNpadButton_L);
    expect(!strcmp(g_app.setups.items[0].name, "Fast one") && g_app.setups_cursor == 1 && onCard(), "L moves it up");
    expect(tap(HIT_SETUP_ACTION, SETUPS_DOWN) && !strcmp(g_app.setups.items[1].name, "Fast one") &&
               g_app.setups_cursor == 2, "the Down chip moves it down");
    type("Fast", SYSTEM_KEYBOARD_OK);
    press(HidNpadButton_Y);
    expect(!strcmp(g_app.setups.items[1].name, "Fast") && onCard(), "Y renames it");
    type("Faster", SYSTEM_KEYBOARD_OK);
    expect(tap(HIT_SETUP_ACTION, SETUPS_RENAME) && !strcmp(g_app.setups.items[1].name, "Faster"), "so does its chip");
    g_app.setups_cursor = 3;
    press(HidNpadButton_X);
    expect(g_app.setups.count == 3 && g_app.setups_armed == 2, "X once only asks");
    render("setups_take_out");
    press(HidNpadButton_Up);
    expect(g_app.setups_armed == -1, "moving away forgets it");
    press(HidNpadButton_Down);
    expect(tap(HIT_SETUP_ACTION, SETUPS_TAKE_OUT) && tap(HIT_SETUP_ACTION, SETUPS_TAKE_OUT) &&
               g_app.setups.count == 2 && onCard(), "its chip twice takes it out");
}

static void loadFlow(void)
{
    g_app.setups_cursor = 1;  // "Ballad", 72 in 4/4.
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_NONE && g_app.config.bpm == 72 && g_app.config.beats == 4, "A loads it");
    frame(16);
    expect(g_engine.metronome.bpm_next == 72, "and the metronome has it");
    renderNotice("setups_loaded");
    appOpenSetups(&g_app);
    expect(tap(HIT_SETUP_ROW, 2) && tap(HIT_SETUP_ROW, 2) && g_app.config.bpm == 150 && g_app.config.beat_unit == 8,
           "a tap picks, and a tap again loads");
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
    appOpenSetups(&g_app);
    press(HidNpadButton_B);
    expect(g_app.overlay == OVERLAY_MENU && g_app.menu_cursor == MENU_SETUPS, "B goes back to the menu");
    press(HidNpadButton_A);
    expect(tap(HIT_SETUP_ACTION, SETUPS_BACK) && g_app.overlay == OVERLAY_MENU, "the Back pill too");
    press(HidNpadButton_B);
}

static void fullFlow(void)
{
    appOpenSetups(&g_app);
    type("Song", SYSTEM_KEYBOARD_OK);
    while (g_app.setups.count < SETUPS_MAX) {
        g_app.setups_cursor = 0;
        press(HidNpadButton_A);
    }
    g_app.setups_cursor = 0;
    press(HidNpadButton_A);
    expect(g_app.setups.count == SETUPS_MAX && g_app.notices.count > 0, "full: it says so");
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
    press(HidNpadButton_Up);
    expect(g_app.setups_cursor == SETUPS_MAX, "up from the top goes to the last one");
    type("Renamed", SYSTEM_KEYBOARD_OK);  // So that a tap on Rename changes it.
    render("setups_full");
    while (g_app.setups.count > 2) {
        g_app.setups_cursor = g_app.setups.count;
        press(HidNpadButton_X);
        press(HidNpadButton_X);
    }
    expect(onCard(), "the card has what's left");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_NONE, "+ closes it");
    g_app.config.bpm = 120;
    g_app.config.beats = 4;
    g_app.config.beat_unit = 4;
}

void previewSetups(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    saveFlow();
    editFlow();
    loadFlow();
    fullFlow();
}
