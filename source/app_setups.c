// SPDX-License-Identifier: MIT
// Saved setups (+ menu): save the metronome as it is with a name, load one,
// rename it, take it out (X twice), and put the list in order for a set.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buttons.h"
#include "keyboard_system.h"
#include "lang.h"

#define NONE -1

void appSetupsLoadList(App *app)
{
    setupsLoad(&app->setups, app->config_folder);
}

void appOpenSetups(App *app)
{
    app->overlay = OVERLAY_SETUPS;
    app->setups_cursor = 0;
    app->setups_armed = NONE;
}

static void keep(App *app, uint64_t now_ns)
{
    if (!setupsSave(&app->setups, app->config_folder))
        appNotify(app, NOTICE_ERROR, T("The saved setups couldn't be written on the card."), now_ns);
}

// Asks the console's keyboard for a name. False if cancelled; a keyboard that
// can't open leaves the name as it was.
static bool askName(App *app, Setup *s, uint64_t now_ns)
{
    char typed[SETUP_NAME_MAX * 4 + 1];
    switch (systemKeyboardInput(T("Name of the setup"), s->name, typed, sizeof(typed), SETUP_NAME_MAX)) {
    case SYSTEM_KEYBOARD_OK: setupSetName(s, typed); return true;
    case SYSTEM_KEYBOARD_CANCELLED: return false;
    default:
        appNotify(app, NOTICE_INFO, T("The keyboard couldn't open: the setup keeps the name it has."), now_ns);
        return true;
    }
}

static void saveCurrent(App *app, uint64_t now_ns)
{
    if (app->setups.count >= SETUPS_MAX) {
        appNotify(app, NOTICE_INFO, T("The list is full: take one out first (X twice)."), now_ns);
        return;
    }
    Setup s = setupFromConfig(&app->config);
    char name[SETUP_NAME_MAX + 1];
    snprintf(name, sizeof(name), T("Setup %d"), app->setups.count + 1);
    setupSetName(&s, name);
    if (!askName(app, &s, now_ns))
        return;
    setupsAdd(&app->setups, s);
    app->setups_cursor = app->setups.count;  // On the new one.
    keep(app, now_ns);
}

static void load(App *app, int index, uint64_t now_ns)
{
    const Setup *s = &app->setups.items[index];
    setupApply(s, &app->config);
    if (app->accents_cursor >= app->config.beats)
        app->accents_cursor = app->config.beats - 1;
    appMetroSync(app);
    appChanged(app, now_ns);
    app->overlay = OVERLAY_NONE;
    char message[NOTICE_TEXT_MAX];
    snprintf(message, sizeof(message), T("%s: ready"), s->name);
    appNotify(app, NOTICE_DONE, message, now_ns);
}

static void renameSetup(App *app, int index, uint64_t now_ns)
{
    Setup s = app->setups.items[index];
    if (askName(app, &s, now_ns)) {
        app->setups.items[index] = s;
        keep(app, now_ns);
    }
}

// X once asks, X again on the same one takes it out.
static void takeOut(App *app, int index, uint64_t now_ns)
{
    if (app->setups_armed != index) {
        app->setups_armed = index;
        return;
    }
    setupsRemove(&app->setups, index);
    app->setups_armed = NONE;
    if (app->setups_cursor > app->setups.count)
        app->setups_cursor = app->setups.count;
    keep(app, now_ns);
}

static void moveSetup(App *app, int index, int delta, uint64_t now_ns)
{
    int before = app->setups_cursor;
    setupsMove(&app->setups, index, delta);
    int to = index + delta;
    if (to >= 0 && to < app->setups.count) {
        app->setups_cursor = to + 1;
        keep(app, now_ns);
    } else {
        app->setups_cursor = before;
    }
}

void appSetupsAction(App *app, SetupsAction action, uint64_t now_ns)
{
    int row = app->setups_cursor, index = row - 1;
    if (action == SETUPS_BACK) {
        app->overlay = OVERLAY_MENU;
        app->menu_cursor = MENU_SETUPS;
        return;
    }
    if (action != SETUPS_TAKE_OUT)
        app->setups_armed = NONE;
    if (row == 0) {
        if (action == SETUPS_CHOOSE)
            saveCurrent(app, now_ns);
        return;
    }
    if (index < 0 || index >= app->setups.count)
        return;
    switch (action) {
    case SETUPS_CHOOSE: load(app, index, now_ns); break;
    case SETUPS_RENAME: renameSetup(app, index, now_ns); break;
    case SETUPS_TAKE_OUT: takeOut(app, index, now_ns); break;
    case SETUPS_UP: moveSetup(app, index, -1, now_ns); break;
    case SETUPS_DOWN: moveSetup(app, index, 1, now_ns); break;
    default: break;
    }
}

void appSetupsTapRow(App *app, int row, uint64_t now_ns)
{
    if (row == app->setups_cursor) {
        appSetupsAction(app, SETUPS_CHOOSE, now_ns);
        return;
    }
    app->setups_cursor = row;
    app->setups_armed = NONE;
}

void appSetupsButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    int rows = app->setups.count + 1;
    if (pressed & (BUTTONS_UP | BUTTONS_DOWN)) {
        app->setups_cursor = (app->setups_cursor + (pressed & BUTTONS_UP ? rows - 1 : 1)) % rows;
        app->setups_armed = NONE;
    }
    if (pressed & HidNpadButton_Plus)
        app->overlay = OVERLAY_NONE;
    else if (pressed & HidNpadButton_B)
        appSetupsAction(app, SETUPS_BACK, now_ns);
    else if (pressed & HidNpadButton_A)
        appSetupsAction(app, SETUPS_CHOOSE, now_ns);
    else if (pressed & HidNpadButton_Y)
        appSetupsAction(app, SETUPS_RENAME, now_ns);
    else if (pressed & HidNpadButton_X)
        appSetupsAction(app, SETUPS_TAKE_OUT, now_ns);
    else if (pressed & HidNpadButton_L)
        appSetupsAction(app, SETUPS_UP, now_ns);
    else if (pressed & HidNpadButton_R)
        appSetupsAction(app, SETUPS_DOWN, now_ns);
}
