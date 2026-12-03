// SPDX-License-Identifier: MIT
#include "settings.h"

#include <stddef.h>

#include "lang.h"

static const struct {
    const char *label, *help;
} ROWS[SETTING_COUNT] = {
    [SETTING_OPEN_SOUND] = {N_("Sound"), N_("The click, volumes, the delay of the beat's light, and latency.")},
    [SETTING_OPEN_PRACTICE] = {N_("Practice"), N_("The speed trainer, silent bars to keep the time alone, and a count-in.")},
    [SETTING_OPEN_TUNING] = {N_("Tuning"), N_("A4, calibration, names of the notes, and the instrument.")},
    [SETTING_OPEN_DISPLAY] = {N_("Display"), N_("Language, colors, background, clock and the tab KaiJam opens on.")},
    [SETTING_ABOUT] = {N_("About"), N_("KaiJam's version, updates, credits and licenses, and diagnostics.")},
    [SETTING_CLICK_SOUND] = {N_("Metronome's sound"), N_("All of them are made by KaiJam itself, without recordings.")},
    [SETTING_CLICK_VOLUME] = {N_("Metronome's volume"), N_("Apart from the console's own volume.")},
    [SETTING_TONE_VOLUME] = {N_("Tones' volume"), N_("Apart from the console's own volume.")},
    [SETTING_INST_VOLUME] = {N_("Instruments' volume"), N_("The MIDI files', apart from the console's own volume.")},
    [SETTING_LIGHT_DELAY] = {N_("Delay of the beat's light"),
                             N_("If the light and the sound don't match: a TV or Bluetooth headphones sound late. "
                                "Raise it until they do.")},
    [SETTING_LATENCY] = {N_("Latency"),
                         N_("Lowest and Low: sound comes sooner after a touch. Safe: if you hear it cut. Bluetooth "
                            "headphones add their own delay.")},
    [SETTING_A4] = {N_("A4"), N_("The frequency of the A above middle C, for Tones and the Tuner.")},
    [SETTING_CALIBRATION] = {N_("Calibration"),
                             N_("Added to every note of Tones and the Tuner, if another tuner you trust differs.")},
    [SETTING_NOTE_NAMES] = {N_("Names of the notes"), N_("How Tones and the Tuner name the notes.")},
    [SETTING_INSTRUMENT] = {N_("Instrument"), N_("Its strings show in Tones and the Tuner (X there changes it too).")},
    [SETTING_CUSTOM_STRINGS] = {N_("Strings of My tuning"),
                                N_("How many strings My tuning has. Their notes are changed in Tones.")},
    [SETTING_LANGUAGE] = {N_("Language"),
                          N_("The language KaiJam is shown in. More can be added as files in the lang folder of "
                             "KaiJam's config folder.")},
    [SETTING_ACCENT] = {N_("Accent color"), N_("Highlights and buttons.")},
    [SETTING_BACKGROUND] = {N_("Background"),
                            N_("JPEG or PNG images in the Backgrounds folder of KaiJam's config folder, darkened so "
                               "text stays readable.")},
    [SETTING_BLUR] = {N_("Background blur"), N_("How soft the background image is.")},
    [SETTING_CLOCK] = {N_("Clock"), N_("The clock at the top right.")},
    [SETTING_START] = {N_("Start in"), N_("The tab KaiJam opens on.")},
    [SETTING_TRAINER] = {N_("Speed trainer"),
                         N_("Starts at the tempo set, and goes up by a step every few bars. Also in the Metronome tab.")},
    [SETTING_TRAINER_TO] = {N_("Up to"), N_("The tempo it stops at. Lower than the start: it slows down instead.")},
    [SETTING_TRAINER_STEP] = {N_("Step"), N_("Beats per minute added each time.")},
    [SETTING_TRAINER_EVERY] = {N_("How often"), N_("Bars at each tempo before the next step.")},
    [SETTING_MUTE] = {N_("Silent bars"),
                      N_("Plays some bars, then leaves some silent: keep the time alone. Also in the Metronome tab.")},
    [SETTING_MUTE_PLAY] = {N_("Bars played"), N_("Bars with clicks before the silent ones.")},
    [SETTING_MUTE_SILENT] = {N_("Bars silent"), N_("Bars without clicks. The beats still light up.")},
    [SETTING_COUNT_IN] = {N_("Count-in"),
                          N_("A bar of clicks before the metronome starts, and before a tone of Tones sounds.")},
    [SETTING_CREDITS] = {N_("Credits and licenses"),
                         N_("Who made KaiJam and what it's built with, and their licenses.")},
    [SETTING_UPDATE_CHECK] = {N_("Look for new versions"),
                              N_("Asks GitHub once a day whether there's a newer KaiJam, and says so.")},
    [SETTING_UPDATE_NOW] = {N_("New version"),
                            N_("A looks for one now, or installs the one found (checked against GitHub's SHA-256).")},
    [SETTING_OPEN_DIAGNOSTICS] = {N_("Diagnostics"), N_("Numbers about the sound, the touch screen and the microphone.")},
    [SETTING_DIAG_GAPS] = {N_("Cuts in the sound"), N_("Times the sound ran out since KaiJam opened. 0 is right.")},
    [SETTING_DIAG_BUFFER] = {N_("Sound buffers"), N_("How much sound waits to be played.")},
    [SETTING_DIAG_SLOWEST] = {N_("Slowest buffer"), N_("The longest a buffer took to make.")},
    [SETTING_DIAG_FINGERS] = {N_("Most fingers at once"), N_("How many fingers the touch screen has seen together.")},
    [SETTING_DIAG_TOUCH_SOUND] = {N_("Touch to sound, in KaiJam"),
                                  N_("From reading a finger on the Piano or the Pads to the sound leaving KaiJam. The "
                                     "screen and the speaker add their own.")},
    [SETTING_DIAG_MIC] = {N_("Microphone"), N_("Open only in the Tuner. Here it's always closed: this is the last time.")},
    [SETTING_DIAG_MIC_GAPS] = {N_("Microphone's late blocks"),
                               N_("Blocks of sound that came late, and waits with none, the last time it was open.")},
};

// Each page's title, the row that opens it, and its rows (ended by SETTING_COUNT).
static const struct {
    const char *title;
    SettingRow opener;
    SettingsPage parent;
    SettingRow rows[SETTINGS_PAGE_MAX_ROWS];
} PAGES[SETTINGS_PAGE_COUNT] = {
    [SETTINGS_PAGE_MAIN] = {N_("Settings"), SETTING_COUNT, SETTINGS_PAGE_MAIN,
                            {SETTING_OPEN_SOUND, SETTING_OPEN_PRACTICE, SETTING_OPEN_TUNING, SETTING_OPEN_DISPLAY, SETTING_ABOUT, SETTING_COUNT}},
    [SETTINGS_PAGE_SOUND] = {N_("Sound"), SETTING_OPEN_SOUND, SETTINGS_PAGE_MAIN,
                             {SETTING_CLICK_SOUND, SETTING_CLICK_VOLUME, SETTING_TONE_VOLUME, SETTING_INST_VOLUME,
                              SETTING_LIGHT_DELAY,
                              SETTING_LATENCY, SETTING_COUNT}},
    [SETTINGS_PAGE_PRACTICE] = {N_("Practice"), SETTING_OPEN_PRACTICE, SETTINGS_PAGE_MAIN,
                                {SETTING_TRAINER, SETTING_TRAINER_TO, SETTING_TRAINER_STEP, SETTING_TRAINER_EVERY,
                                 SETTING_MUTE, SETTING_MUTE_PLAY, SETTING_MUTE_SILENT, SETTING_COUNT_IN, SETTING_COUNT}},
    [SETTINGS_PAGE_TUNING] = {N_("Tuning"), SETTING_OPEN_TUNING, SETTINGS_PAGE_MAIN,
                              {SETTING_A4, SETTING_CALIBRATION, SETTING_NOTE_NAMES, SETTING_INSTRUMENT,
                               SETTING_CUSTOM_STRINGS, SETTING_COUNT}},
    [SETTINGS_PAGE_DISPLAY] = {N_("Display"), SETTING_OPEN_DISPLAY, SETTINGS_PAGE_MAIN,
                               {SETTING_LANGUAGE, SETTING_ACCENT, SETTING_BACKGROUND, SETTING_BLUR, SETTING_CLOCK,
                                SETTING_START, SETTING_COUNT}},
    [SETTINGS_PAGE_ABOUT] = {N_("About"), SETTING_ABOUT, SETTINGS_PAGE_MAIN,
                             {SETTING_CREDITS, SETTING_UPDATE_CHECK, SETTING_UPDATE_NOW, SETTING_OPEN_DIAGNOSTICS,
                              SETTING_COUNT}},
    [SETTINGS_PAGE_DIAGNOSTICS] = {N_("Diagnostics"), SETTING_OPEN_DIAGNOSTICS, SETTINGS_PAGE_ABOUT,
                                   {SETTING_DIAG_GAPS, SETTING_DIAG_BUFFER, SETTING_DIAG_SLOWEST, SETTING_DIAG_FINGERS,
                                    SETTING_DIAG_TOUCH_SOUND, SETTING_DIAG_MIC, SETTING_DIAG_MIC_GAPS, SETTING_COUNT}},
};

static bool validPage(int page)
{
    return page >= 0 && page < SETTINGS_PAGE_COUNT;
}

int settingsPageRows(SettingsPage page, SettingRow rows[SETTINGS_PAGE_MAX_ROWS])
{
    int n = 0;
    if (!validPage((int)page))
        return 0;
    while (n < SETTINGS_PAGE_MAX_ROWS && PAGES[page].rows[n] != SETTING_COUNT) {
        rows[n] = PAGES[page].rows[n];
        n++;
    }
    return n;
}

const char *settingsPageTitle(SettingsPage page)
{
    return validPage((int)page) ? T(PAGES[page].title) : "";
}

bool settingOpensPage(SettingRow row, SettingsPage *page)
{
    for (int p = SETTINGS_PAGE_MAIN + 1; p < SETTINGS_PAGE_COUNT; p++)
        if (PAGES[p].opener == row) {
            *page = (SettingsPage)p;
            return true;
        }
    return false;
}

SettingRow settingPageOpener(SettingsPage page)
{
    return validPage((int)page) && page != SETTINGS_PAGE_MAIN ? PAGES[page].opener : SETTING_OPEN_SOUND;
}

SettingsPage settingPageParent(SettingsPage page)
{
    return validPage((int)page) ? PAGES[page].parent : SETTINGS_PAGE_MAIN;
}

const char *settingsRowLabel(SettingRow row)
{
    return (int)row >= 0 && row < SETTING_COUNT ? T(ROWS[row].label) : "";
}

const char *settingsRowHelp(SettingRow row)
{
    return (int)row >= 0 && row < SETTING_COUNT ? T(ROWS[row].help) : "";
}

bool settingsRowEditable(SettingRow row)
{
    return (row >= SETTING_CLICK_SOUND && row <= SETTING_PRACTICE_LAST) || row == SETTING_UPDATE_CHECK;
}

bool settingsRowShown(SettingRow row)
{
    return row >= SETTING_DIAG_GAPS && row < SETTING_COUNT;
}
