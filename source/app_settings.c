// SPDX-License-Identifier: MIT
// The + menu, the Settings pages and About: their buttons, and what each
// setting does when it changes.
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "app.h"
#include "buttons.h"
#include "lang.h"
#include "languages.h"
#include "liveinput.h"
#include "practice.h"
#include "settings.h"
#include "theme.h"

#define CALIBRATION_STEP 5  // Half a cent.

void appOpenMenu(App *app)
{
    app->overlay = OVERLAY_MENU;
    app->menu_cursor = MENU_SETTINGS;
}

void appAskExit(App *app)
{
    app->overlay = OVERLAY_EXIT;
    app->menu_cursor = EXIT_CONFIRM;
}

void appChooseMenuItem(App *app, int item, uint64_t now_ns)
{
    switch (app->overlay) {
    case OVERLAY_EXIT:
        app->quit = item == EXIT_CONFIRM;
        app->overlay = OVERLAY_NONE;
        break;
    case OVERLAY_MIC: appTunerChooseNotice(app, item, now_ns); break;
    case OVERLAY_MENU:
        if (item == MENU_EXIT)
            appAskExit(app);
        else if (item == MENU_SETUPS)
            appOpenSetups(app);
        else
            appOpenSettings(app);
        break;
    default: break;
    }
}

static void openPage(App *app, SettingsPage page)
{
    SettingRow rows[SETTINGS_PAGE_MAX_ROWS];
    settingsPageRows(page, rows);
    app->settings_page = page;
    app->settings_cursor = rows[0];
}

void appOpenSettings(App *app)
{
    app->overlay = OVERLAY_SETTINGS;
    openPage(app, SETTINGS_PAGE_MAIN);
    // The images there are now: a new one shows the next time Settings opens.
    app->background_count = backgroundList(app->config_folder, app->backgrounds, BACKGROUND_MAX_IMAGES);
}

void appSettingsBack(App *app)
{
    SettingsPage page = (SettingsPage)app->settings_page;
    if (page == SETTINGS_PAGE_MAIN) {
        app->overlay = OVERLAY_NONE;
        return;
    }
    app->settings_page = settingPageParent(page);
    app->settings_cursor = settingPageOpener(page);
}

static int wrap(int value, int delta, int count)
{
    return ((value + delta) % count + count) % count;
}

// Latency steps from the shortest to the safest: Lowest, Low, Safe.
static int latencyStep(int latency, int delta)
{
    static const int ORDER[LATENCY_COUNT] = {LATENCY_LOWEST, LATENCY_LOW, LATENCY_SAFE};
    int at = 0;
    while (at < LATENCY_COUNT - 1 && ORDER[at] != latency)
        at++;
    return ORDER[wrap(at, delta, LATENCY_COUNT)];
}

static int clamp(int value, int lo, int hi)
{
    return value < lo ? lo : value > hi ? hi : value;
}

// The background now chosen, 0 for none and i + 1 for backgrounds[i].
static size_t backgroundIndex(const App *app)
{
    for (size_t i = 0; i < app->background_count; i++)
        if (strcmp(app->backgrounds[i], app->config.background) == 0)
            return i + 1;
    return 0;
}

static void changeBackground(App *app, int delta, uint64_t now_ns)
{
    int choices = (int)app->background_count + 1;
    if (choices == 1) {
        char message[NOTICE_TEXT_MAX + CONFIG_FOLDER_MAX];
        snprintf(message, sizeof(message), T("Put JPEG or PNG images in %s/Backgrounds first."), app->config_folder);
        appNotify(app, NOTICE_INFO, message, now_ns);
        return;
    }
    int index = wrap((int)backgroundIndex(app), delta, choices);
    const char *name = index == 0 ? "" : app->backgrounds[index - 1];
    snprintf(app->config.background, sizeof(app->config.background), "%s", name);
    if (!backgroundLoad(app->config_folder, name, app->config.background_blur))
        appNotify(app, NOTICE_ERROR, T("That image couldn't be opened (too big, or not a JPEG or PNG)."), now_ns);
}

static void useLanguage(App *app)
{
    if (!languageUse(app->config.language))
        snprintf(app->config.language, sizeof(app->config.language), "%s", "en");  // Gone: English.
    snprintf(app->config.language_name, sizeof(app->config.language_name), "%s",
             languageName(languageIndex(app->config.language)));
}

void appStartLanguages(App *app)
{
    char folder[CONFIG_FOLDER_MAX + 8];
    snprintf(folder, sizeof(folder), "%s/lang", app->config_folder);
    mkdir(folder, 0777);  // Where to put more languages' files, there to be seen.
    languagesFind(folder);
    useLanguage(app);
}

static void changeLanguage(App *app, int delta)
{
    int index = wrap(languageIndex(app->config.language), delta, languagesCount());
    snprintf(app->config.language, sizeof(app->config.language), "%s", languageId(index));
    useLanguage(app);
}

// My tuning's strings: one more repeats the last one's note; one less goes from the end.
static void changeCustomStrings(App *app, int delta)
{
    Tuning *t = &app->config.custom;
    int count = clamp(t->count + delta, TUNING_CUSTOM_MIN, TUNING_STRINGS_MAX);
    if (count > t->count)
        t->notes[count - 1] = t->notes[t->count - 1];
    t->count = count;
    app->tuner_string = TUNER_AUTO;
}

static void changeSound(App *app, int row, int delta)
{
    Config *c = &app->config;
    switch (row) {
    case SETTING_CLICK_SOUND: c->click_sound = wrap(c->click_sound, delta, CLICK_COUNT); break;
    case SETTING_CLICK_VOLUME: c->click_volume = clamp(c->click_volume + delta * VOLUME_STEP, 0, 100); break;
    case SETTING_TONE_VOLUME: c->tone_volume = clamp(c->tone_volume + delta * VOLUME_STEP, 0, 100); break;
    case SETTING_INST_VOLUME: c->inst_volume = clamp(c->inst_volume + delta * VOLUME_STEP, 0, 100); break;
    case SETTING_LIGHT_DELAY:
        c->light_delay = clamp(c->light_delay + delta * LIGHT_DELAY_STEP, LIGHT_DELAY_MIN, LIGHT_DELAY_MAX);
        break;
    case SETTING_LATENCY:
        c->latency = latencyStep(c->latency, delta);
        audioOutSetBuffer(configBufferFrames(c->latency));
        break;
    default: break;
    }
    appMetroSync(app);
    if (row == SETTING_CLICK_SOUND && !app->metro_on) {  // Heard as it's chosen.
        EngineCommand click = {.type = ENGINE_CLICK, .kind = c->click_sound, .accent = METER_STRONG};
        engineSend(app->engine, ENGINE_FROM_APP, &click);
    }
}

static void changeTuning(App *app, int row, int delta, uint64_t now_ns)
{
    Config *c = &app->config;
    switch (row) {
    case SETTING_A4: appSetA4(app, c->a4 + delta, now_ns); break;
    case SETTING_CALIBRATION:
        c->calibration = clamp(c->calibration + delta * CALIBRATION_STEP, -TUNING_CALIBRATION_MAX, TUNING_CALIBRATION_MAX);
        break;
    case SETTING_NOTE_NAMES: c->note_names = wrap(c->note_names, delta, NOTES_COUNT); break;
    case SETTING_INSTRUMENT: appSetInstrument(app, delta, now_ns); break;
    case SETTING_CUSTOM_STRINGS: changeCustomStrings(app, delta); break;
    default: break;
    }
    appToneSync(app);
}

static void changeDisplay(App *app, int row, int delta, uint64_t now_ns)
{
    Config *c = &app->config;
    switch (row) {
    case SETTING_LANGUAGE: changeLanguage(app, delta); break;
    case SETTING_ACCENT: c->accent = wrap(c->accent, delta, THEME_ACCENT_COUNT); break;
    case SETTING_BACKGROUND: changeBackground(app, delta, now_ns); break;
    case SETTING_BLUR:
        c->background_blur = wrap(c->background_blur, delta, BLUR_COUNT);
        backgroundSetBlur(c->background_blur);
        break;
    case SETTING_CLOCK: c->clock_24h = !c->clock_24h; break;
    case SETTING_START: c->start_view = wrap(c->start_view, delta, START_COUNT); break;
    default: break;
    }
}

void appChangeSetting(App *app, int row, int delta, uint64_t now_ns)
{
    if (!settingsRowEditable((SettingRow)row))
        return;
    bool practice = row >= SETTING_PRACTICE_FIRST && row <= SETTING_PRACTICE_LAST;
    if (practice)
        practiceChange(&app->config, (SettingRow)row, delta);
    else if (row <= SETTING_LATENCY)
        changeSound(app, row, delta);
    else if (row <= SETTING_CUSTOM_STRINGS)
        changeTuning(app, row, delta, now_ns);
    else if (row == SETTING_UPDATE_CHECK)
        app->config.update_check = !app->config.update_check;
    else
        changeDisplay(app, row, delta, now_ns);
    if (practice)
        appMetroSendPractice(app);
    appChanged(app, now_ns);
}

void appActivateSetting(App *app, int row, uint64_t now_ns)
{
    SettingsPage page;
    if (settingOpensPage((SettingRow)row, &page))
        openPage(app, page);
    else if (row == SETTING_CREDITS)
        app->overlay = OVERLAY_ABOUT;
    else if (row == SETTING_UPDATE_NOW)
        appUpdatesActivate(app, now_ns);
    else
        appChangeSetting(app, row, 1, now_ns);
}

static const char *clickName(int kind)
{
    static const char *const NAMES[CLICK_COUNT] = {N_("Wood"), N_("Beep"), N_("Tick"), N_("Bell")};
    return kind >= 0 && kind < CLICK_COUNT ? T(NAMES[kind]) : "";
}

static void micValue(const App *app, char *out, size_t size)
{
    const MicStatus *m = &app->mic_last;
    if (m->step && m->step[0])
        snprintf(out, size, T("Failed: %s (0x%x)"), m->step, (unsigned)m->code);
    else if (m->written)
        snprintf(out, size, T("Worked: %d s"), (int)(m->written / PITCH_RATE));
    else
        snprintf(out, size, "%s", T("Not used yet"));
}

static void diagnosticValue(const App *app, int row, char *out, size_t size)
{
    AudioOutStats s = audioOutStats();
    switch (row) {
    case SETTING_DIAG_GAPS: snprintf(out, size, "%u", s.gaps + s.refused); break;
    case SETTING_DIAG_BUFFER:
        snprintf(out, size, "%d x %.0f ms", AUDIO_OUT_BUFFERS, s.buffer * 1000.0 / AUDIO_OUT_RATE);
        break;
    case SETTING_DIAG_SLOWEST: snprintf(out, size, "%.2f ms", s.slowest_us / 1000.0); break;
    case SETTING_DIAG_FINGERS: snprintf(out, size, "%d", liveInputMostFingers()); break;
    case SETTING_DIAG_TOUCH_SOUND: appKeysLatencyValue(app, out, size); break;
    case SETTING_DIAG_MIC: micValue(app, out, size); break;
    case SETTING_DIAG_MIC_GAPS: snprintf(out, size, "%d / %d", app->mic_last.gaps, app->mic_last.stalls); break;
    default: out[0] = '\0'; break;
    }
}

static void soundValue(const Config *c, int row, char *out, size_t size)
{
    switch (row) {
    case SETTING_CLICK_SOUND: snprintf(out, size, "%s", clickName(c->click_sound)); break;
    case SETTING_CLICK_VOLUME: snprintf(out, size, "%d%%", c->click_volume); break;
    case SETTING_TONE_VOLUME: snprintf(out, size, "%d%%", c->tone_volume); break;
    case SETTING_INST_VOLUME: snprintf(out, size, "%d%%", c->inst_volume); break;
    case SETTING_LIGHT_DELAY: snprintf(out, size, "%+d ms", c->light_delay); break;
    case SETTING_LATENCY:
        snprintf(out, size, "%s",
                 c->latency == LATENCY_LOW ? T("Low") : c->latency == LATENCY_SAFE ? T("Safe") : T("Lowest"));
        break;
    case SETTING_A4: snprintf(out, size, "%d Hz", c->a4); break;
    case SETTING_CALIBRATION: snprintf(out, size, T("%+.1f cents"), c->calibration / 10.0); break;
    case SETTING_NOTE_NAMES:
        snprintf(out, size, "%s", c->note_names == NOTES_LETTERS ? "C D E" : "Do Re Mi");
        break;
    case SETTING_INSTRUMENT: snprintf(out, size, "%s", instrumentName(c->instrument)); break;
    case SETTING_CUSTOM_STRINGS: snprintf(out, size, "%d", c->custom.count); break;
    default: out[0] = '\0'; break;
    }
}

void appSettingValue(const App *app, int row, char *out, size_t size)
{
    static const char *const VIEWS[START_COUNT] = {N_("Metronome"), N_("Tones"), N_("Tuner"), N_("Piano"),
                                                   N_("Pads"),      N_("MIDI")};
    const Config *c = &app->config;
    switch (row) {
    case SETTING_LANGUAGE: snprintf(out, size, "%s", c->language_name[0] ? c->language_name : "English"); break;
    case SETTING_ACCENT: snprintf(out, size, "%s", themeAccentName(c->accent)); break;
    case SETTING_BACKGROUND: snprintf(out, size, "%s", c->background[0] ? c->background : T("None")); break;
    case SETTING_BLUR: snprintf(out, size, "%s", backgroundBlurName(c->background_blur)); break;
    case SETTING_CLOCK: snprintf(out, size, "%s", c->clock_24h ? T("24-hour (21:47)") : T("12-hour (9:47 PM)")); break;
    case SETTING_START: snprintf(out, size, "%s", T(VIEWS[c->start_view])); break;
    case SETTING_ABOUT: snprintf(out, size, "KaiJam %s", KAIJAM_VERSION); break;
    case SETTING_UPDATE_CHECK: snprintf(out, size, "%s", c->update_check ? T("On") : T("Off")); break;
    case SETTING_UPDATE_NOW: appUpdatesValue(app, out, size); break;
    default:
        if (row >= SETTING_PRACTICE_FIRST && row <= SETTING_PRACTICE_LAST)
            practiceValue(c, (SettingRow)row, out, size);
        else if (settingsRowShown((SettingRow)row))
            diagnosticValue(app, row, out, size);
        else
            soundValue(c, row, out, size);
        break;
    }
}

// --- Buttons ---

// + in the menu asks "Exit KaiJam?", and + there exits.
static void handleMenu(App *app, uint64_t pressed, uint64_t now_ns)
{
    int count = app->overlay == OVERLAY_EXIT ? EXIT_COUNT : app->overlay == OVERLAY_MIC ? MIC_COUNT : MENU_COUNT;
    if (pressed & HidNpadButton_Plus) {
        if (app->overlay == OVERLAY_EXIT)
            app->quit = true;
        else if (app->overlay == OVERLAY_MENU)
            appAskExit(app);
        else
            appTunerChooseNotice(app, MIC_LATER, now_ns);
        return;
    }
    if (pressed & BUTTONS_UP)
        app->menu_cursor = wrap(app->menu_cursor, -1, count);
    if (pressed & BUTTONS_DOWN)
        app->menu_cursor = wrap(app->menu_cursor, 1, count);
    if ((pressed & HidNpadButton_B) && app->overlay == OVERLAY_MIC)
        appTunerChooseNotice(app, MIC_LATER, now_ns);
    else if (pressed & HidNpadButton_B)
        app->overlay = OVERLAY_NONE;
    else if (pressed & HidNpadButton_A)
        appChooseMenuItem(app, app->menu_cursor, now_ns);
}

// Up or down a row on the page shown, wrapping.
static void moveSettingsCursor(App *app, int delta)
{
    SettingRow rows[SETTINGS_PAGE_MAX_ROWS];
    int count = settingsPageRows((SettingsPage)app->settings_page, rows), at = 0;
    for (int i = 0; i < count; i++)
        if ((int)rows[i] == app->settings_cursor)
            at = i;
    app->settings_cursor = rows[wrap(at, delta, count)];
}

static void handleSettings(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & HidNpadButton_Plus) {
        app->overlay = OVERLAY_NONE;
        return;
    }
    if (pressed & BUTTONS_UP)
        moveSettingsCursor(app, -1);
    if (pressed & BUTTONS_DOWN)
        moveSettingsCursor(app, 1);
    int row = app->settings_cursor;
    SettingsPage page;
    if (settingsRowEditable((SettingRow)row)) {
        if (pressed & BUTTONS_LEFT)
            appChangeSetting(app, row, -1, now_ns);
        if (pressed & BUTTONS_RIGHT)
            appChangeSetting(app, row, 1, now_ns);
    } else if ((pressed & BUTTONS_RIGHT) && settingOpensPage((SettingRow)row, &page)) {
        appActivateSetting(app, row, now_ns);
        return;
    }
    if (pressed & HidNpadButton_A)
        appActivateSetting(app, app->settings_cursor, now_ns);
    else if (pressed & HidNpadButton_B)
        appSettingsBack(app);
}

void appHandleOverlay(App *app, uint64_t pressed, uint64_t now_ns)
{
    switch (app->overlay) {
    case OVERLAY_MENU:
    case OVERLAY_EXIT:
    case OVERLAY_MIC: handleMenu(app, pressed, now_ns); break;
    case OVERLAY_SETTINGS: handleSettings(app, pressed, now_ns); break;
    case OVERLAY_SETUPS: appSetupsButtons(app, pressed, now_ns); break;
    case OVERLAY_ABOUT:
        if (pressed & (HidNpadButton_A | HidNpadButton_B))
            app->overlay = OVERLAY_SETTINGS;
        if (pressed & HidNpadButton_Plus)
            app->overlay = OVERLAY_NONE;
        break;
    default: break;
    }
}
