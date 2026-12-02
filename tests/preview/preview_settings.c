// The preview's Settings: each page by button and by touch, the update
// check's states, the + menu and its exit question.
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "lang.h"
#include "languages.h"
#include "preview.h"
#include "stubs.h"

void settingsPage(SettingRow opener, SettingsPage page, const char *name)
{
    expect(tap(HIT_SETTING, opener) && g_app.settings_page == (int)page, name);
    render(name);
    SettingRow rows[SETTINGS_PAGE_MAX_ROWS];
    int count = settingsPageRows(page, rows);
    for (int i = 0; i < count; i++) {
        if (!settingsRowEditable(rows[i]))
            continue;
        Config saved = g_app.config;
        g_app.settings_cursor = rows[i];
        press(HidNpadButton_Right);
        Config by_button = g_app.config;
        g_app.config = saved;
        bool tapped = tap(HIT_SETTING_STEP, rows[i] * 2 + 1);
        expect(tapped && memcmp(&by_button, &g_app.config, sizeof(saved)) == 0, settingsRowLabel(rows[i]));
        g_app.config = saved;
        languageUse(g_app.config.language[0] ? g_app.config.language : "en");
    }
}

// One notice on screen, drawn, then none.
void renderNotice(const char *name)
{
    g_now += NOTICE_SLIDE_NS;
    g_app.notice_count = noticeVisible(&g_app.notices, g_now, g_app.notice_views);
    render(name);
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
}

static bool updateSays(const char *english_format, const char *arg, int percent)
{
    char want[256], got[256];
    snprintf(want, sizeof(want), T(english_format), arg, percent);
    appSettingValue(&g_app, SETTING_UPDATE_NOW, got, sizeof(got));
    return strcmp(want, got) == 0;
}

// Settings > About > New version, in each state the update check can be in (updatefetch.h).
static void updateFlow(void)
{
    g_app.notices = (Notices){0};
    expect(g_stub_update.state == UPDATE_CHECKING, "it looked at the start (on, never asked before)");
    stubUpdateSet(UPDATE_IDLE, UPDATE_PLACE_LOOSE, "", NULL);
    g_app.settings_cursor = SETTING_UPDATE_NOW;
    expect(updateSays("This is %s: A looks now", KAIJAM_VERSION, 0), "nothing asked yet");
    render("settings_update");
    press(HidNpadButton_A);
    expect(g_stub_update.state == UPDATE_CHECKING && updateSays("Looking...", "", 0), "A looks now");
    frame(16);
    render("settings_update_looking");
    stubUpdateSet(UPDATE_FOUND, UPDATE_PLACE_LOOSE, "v9.0.0", NULL);
    frame(16);
    expect(!strcmp(g_app.config.update_tag, "v9.0.0") && g_app.notices.count == 1, "what it found is said and kept");
    renderNotice("settings_update_found");
    expect(tap(HIT_SETTING, SETTING_UPDATE_NOW) && g_stub_update.state == UPDATE_DOWNLOADING, "a tap installs it");
    g_stub_update.progress = 0.42f;
    expect(updateSays("Downloading %s... %d%%", "9.0.0", 42), "the download's progress");
    render("settings_update_downloading");
    stubUpdateSet(UPDATE_INSTALLED, UPDATE_PLACE_LOOSE, "v9.0.0", NULL);
    frame(16);
    expect(!g_app.config.update_tag[0], "installed: nothing newer is kept");
    renderNotice("settings_update_installed");
    stubUpdateSet(UPDATE_CHECK_FAILED, UPDATE_PLACE_LOOSE, NULL, T("GitHub couldn't be reached."));
    frame(16);
    expect(g_app.notices.count == 1, "asked with A: its failure is said");
    renderNotice("settings_update_failed");
    stubUpdateSet(UPDATE_FOUND, UPDATE_PLACE_BREWSTORE, "v9.0.0", NULL);
    frame(16);
    g_app.notices = (Notices){0};
    press(HidNpadButton_A);
    expect(g_stub_update.state == UPDATE_FOUND && g_app.notices.count == 1, "from Brewstore it only says so");
    g_app.notices = (Notices){0};  // A tap says it again: a notice that's there already wouldn't change.
    g_app.notice_count = 0;
    render("settings_update_brewstore");
    g_app.settings_cursor = SETTING_UPDATE_CHECK;
    press(HidNpadButton_Left);
    expect(!g_app.config.update_check, "the daily look can be turned off");
    press(HidNpadButton_Right);
    g_app.settings_cursor = SETTING_OPEN_DIAGNOSTICS;
    stubUpdateSet(UPDATE_IDLE, UPDATE_PLACE_LOOSE, "", NULL);
}

void settingsScenes(void)
{
    appSetView(&g_app, VIEW_METRONOME, g_now);
    expect(tap(HIT_MENU_BUTTON, 0) && g_app.overlay == OVERLAY_MENU, "a tap on the title opens the menu");
    render("menu");
    expect(tap(HIT_OVERLAY_OUT, 0) && g_app.overlay == OVERLAY_NONE, "a tap outside closes it");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_MENU, "+ opens it");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_EXIT && !g_app.quit, "+ again asks");
    render("exit");
    expect(tap(HIT_MENU_ITEM, EXIT_CANCEL) && g_app.overlay == OVERLAY_NONE && !g_app.quit, "Cancel stays");
    press(HidNpadButton_Plus);
    press(HidNpadButton_Plus);
    press(HidNpadButton_Plus);
    expect(g_app.quit, "+ a third time exits");
    g_app.quit = false;
    g_app.overlay = OVERLAY_NONE;
    press(HidNpadButton_Plus);
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_SETTINGS, "A on Settings opens it");
    render("settings");
    settingsPage(SETTING_OPEN_SOUND, SETTINGS_PAGE_SOUND, "settings_sound");
    press(HidNpadButton_B);
    expect(g_app.settings_page == SETTINGS_PAGE_MAIN && g_app.settings_cursor == SETTING_OPEN_SOUND, "B goes back");
    settingsPage(SETTING_OPEN_TUNING, SETTINGS_PAGE_TUNING, "settings_tuning");
    expect(tap(HIT_SETTINGS_BACK, 0) && g_app.settings_page == SETTINGS_PAGE_MAIN, "the Back button too");
    settingsPage(SETTING_OPEN_DISPLAY, SETTINGS_PAGE_DISPLAY, "settings_display");
    g_app.notices = (Notices){0};
    press(HidNpadButton_B);
    settingsPage(SETTING_ABOUT, SETTINGS_PAGE_ABOUT, "settings_about");
    g_app.settings_cursor = SETTING_CREDITS;
    press(HidNpadButton_A);
    expect(g_app.overlay == OVERLAY_ABOUT, "A on the credits opens them");
    render("about");
    press(HidNpadButton_B);
    updateFlow();
    settingsPage(SETTING_OPEN_DIAGNOSTICS, SETTINGS_PAGE_DIAGNOSTICS, "settings_diagnostics");
    press(HidNpadButton_B);
    expect(g_app.settings_page == SETTINGS_PAGE_ABOUT && g_app.settings_cursor == SETTING_OPEN_DIAGNOSTICS,
           "B goes back to About");
    press(HidNpadButton_Plus);
    expect(g_app.overlay == OVERLAY_NONE, "+ closes Settings");
    appNotify(&g_app, NOTICE_ERROR, T("The microphone couldn't be opened."), g_now);
    g_now += NOTICE_SLIDE_NS;
    g_app.notice_count = noticeVisible(&g_app.notices, g_now, g_app.notice_views);
    render("notice");
    g_app.notices = (Notices){0};
    g_app.notice_count = 0;
}
