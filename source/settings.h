// SPDX-License-Identifier: MIT
// The Settings pages and their rows (as the other Kai apps'). Pure logic;
// app_settings.c applies them and ui_settings.c draws them.
#pragma once

#include <stdbool.h>

typedef enum {
    // The main page.
    SETTING_OPEN_SOUND,
    SETTING_OPEN_PRACTICE,
    SETTING_OPEN_TUNING,
    SETTING_OPEN_DISPLAY,
    SETTING_ABOUT,
    // Sound.
    SETTING_CLICK_SOUND,
    SETTING_CLICK_VOLUME,
    SETTING_TONE_VOLUME,
    SETTING_INST_VOLUME,
    SETTING_LIGHT_DELAY,
    SETTING_LATENCY,
    // Tuning.
    SETTING_A4,
    SETTING_CALIBRATION,
    SETTING_NOTE_NAMES,
    SETTING_INSTRUMENT,
    SETTING_CUSTOM_STRINGS,
    // Display.
    SETTING_LANGUAGE,
    SETTING_ACCENT,
    SETTING_BACKGROUND,
    SETTING_BLUR,
    SETTING_CLOCK,
    SETTING_START,
    // Practice.
    SETTING_TRAINER,
    SETTING_TRAINER_TO,
    SETTING_TRAINER_STEP,
    SETTING_TRAINER_EVERY,
    SETTING_MUTE,
    SETTING_MUTE_PLAY,
    SETTING_MUTE_SILENT,
    SETTING_COUNT_IN,
    // About.
    SETTING_CREDITS,
    SETTING_UPDATE_CHECK,
    SETTING_UPDATE_NOW,
    SETTING_OPEN_DIAGNOSTICS,
    // Diagnostics: only shown.
    SETTING_DIAG_GAPS,
    SETTING_DIAG_BUFFER,
    SETTING_DIAG_SLOWEST,
    SETTING_DIAG_FINGERS,
    SETTING_DIAG_TOUCH_SOUND,
    SETTING_DIAG_MIC,
    SETTING_DIAG_MIC_GAPS,
    SETTING_COUNT,
} SettingRow;

typedef enum {
    SETTINGS_PAGE_MAIN,
    SETTINGS_PAGE_SOUND,
    SETTINGS_PAGE_PRACTICE,
    SETTINGS_PAGE_TUNING,
    SETTINGS_PAGE_DISPLAY,
    SETTINGS_PAGE_ABOUT,
    SETTINGS_PAGE_DIAGNOSTICS,
    SETTINGS_PAGE_COUNT,
} SettingsPage;

#define SETTINGS_PAGE_MAX_ROWS 9
#define SETTING_PRACTICE_FIRST SETTING_TRAINER
#define SETTING_PRACTICE_LAST SETTING_COUNT_IN

// The rows of a page, in order. Returns how many.
int settingsPageRows(SettingsPage page, SettingRow rows[SETTINGS_PAGE_MAX_ROWS]);
const char *settingsPageTitle(SettingsPage page);
// True for a row that opens a page, and which.
bool settingOpensPage(SettingRow row, SettingsPage *page);
// The row that opens a page, and the page that row is on (Back goes there).
SettingRow settingPageOpener(SettingsPage page);
SettingsPage settingPageParent(SettingsPage page);

const char *settingsRowLabel(SettingRow row);
// A line saying what the row does, shown at the panel's foot for the one picked.
const char *settingsRowHelp(SettingRow row);
// True for rows changed with left and right.
bool settingsRowEditable(SettingRow row);
// True for rows that only show something: A does nothing on them.
bool settingsRowShown(SettingRow row);
