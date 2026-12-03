// Settings kept on the card, the Settings pages, and taps and drags.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "background.h"
#include "check.h"
#include "config.h"
#include "metronome.h"
#include "practice.h"
#include "settings.h"
#include "synth.h"
#include "theme.h"
#include "touch.h"

#define FOLDER TMP_ROOT "/config"

static void writeSettings(const char *text)
{
    FILE *f = fopen(FOLDER "/settings.txt", "w");
    CHECK(f != NULL);
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

static void testRoundTrip(void)
{
    Config a, b;
    configLoad(&a, TMP_ROOT "/nowhere");
    configDefaults(&b);
    CHECK(memcmp(&a, &b, sizeof(a)) == 0 && a.bpm == 120 && a.a4 == 440 && !a.mic_asked);
    CHECK(a.update_check && a.update_checked == 0 && !a.update_tag[0]);  // On, as the other Kai apps.
    a.bpm = 211;
    a.beats = 15;
    a.beat_unit = 16;
    a.accents[15][14] = METER_SILENT;
    a.tone_sound = TONE_PURE;
    a.subdivision = 3;
    a.a4 = 442;
    a.calibration = -25;
    a.light_delay = -60;
    a.instrument = INSTRUMENT_CUSTOM;
    a.custom = (Tuning){7, {33, 40, 45, 50, 55, 59, 64}};
    a.mic_asked = true;
    a.latency = LATENCY_SAFE;
    a.piano_sound = 3;
    a.piano_octave = 5;
    a.piano_sustain = 1;
    a.pads_kit = 1;
    strcpy(a.language, "es");
    strcpy(a.background, "sea.png");
    a.update_check = false;
    a.update_checked = 1795365403LL;
    strcpy(a.update_tag, "v0.2.0");
    CHECK(configSave(&a, FOLDER));
    configLoad(&b, FOLDER);
    CHECK(memcmp(&a, &b, sizeof(a)) == 0);
    CHECK(configBufferFrames(a.latency) == 1024 && configBufferFrames(LATENCY_LOW) == 480);
    CHECK(configBufferFrames(LATENCY_LOWEST) == 240);
    strcpy(a.background, "../x.png");  // Never out of the folder, nor another setting.
    strcpy(a.language, "e\nbpm=20");
    strcpy(a.update_tag, "v1\nbpm=20");
    CHECK(configSave(&a, FOLDER));
    configLoad(&b, FOLDER);
    CHECK(b.background[0] == '\0' && b.language[0] == '\0' && b.update_tag[0] == '\0' && b.bpm == 211);
    CHECK(!configSave(&a, "/proc/nowhere/kaijam"));
}

// A file from before the bar had its beats and its note apart: nothing it had is lost.
static void testOldFile(void)
{
    Config c, d;
    configDefaults(&d);
    writeSettings("accents0=3\naccents1=31\naccents2=301\naccents3=3111\naccents4=31121\naccents5=311211\n"
                  "accents6=311210\naccents7=3121211\naccents8=311211211\naccents9=311211211013\nmeter=9\nbpm=93\n"
                  "tone_wave=1\n");
    configLoad(&c, FOLDER);
    CHECK(c.beats == 12 && c.beat_unit == 8 && c.bpm == 93 && c.tone_sound == TONE_SOFT);
    CHECK(c.accents[12][9] == 0 && c.accents[12][11] == 3 && c.accents[3][1] == 0 && c.accents[6][5] == 0);
    CHECK(memcmp(c.accents[4], d.accents[4], METER_BEATS_MAX) == 0);
    CHECK(configSave(&c, FOLDER));  // And the new file keeps it.
    Config again;
    configLoad(&again, FOLDER);
    CHECK(memcmp(&c, &again, sizeof(c)) == 0);
    CHECK(c.dotted == 0);  // A file from before dotted counting: the bar's note, as it was.
    writeSettings("meter=6\nbpm=60\ndotted=1\n");
    configLoad(&c, FOLDER);
    CHECK(c.dotted == 1 && c.bpm == 60 && practiceDotted(&c));
    writeSettings("meter=6\ndotted=5\n");
    configLoad(&c, FOLDER);
    CHECK(c.dotted == 1);  // Out of range: within it.
    // 6/4 and 6/8 both changed: the bar in use wins.
    writeSettings("meter=5\naccents5=300300\naccents6=311210\ntone_wave=2\n");
    configLoad(&c, FOLDER);
    CHECK(c.beats == 6 && c.beat_unit == 4 && c.accents[6][3] == 3 && c.accents[6][5] == 0 && c.tone_sound == TONE_FORK);
    // The bar in use as it started, with the other changed: as it was heard.
    writeSettings("meter=6\naccents5=300300\naccents6=311211\ntone_wave=0\n");
    configLoad(&c, FOLDER);
    CHECK(c.beat_unit == 8 && memcmp(c.accents[6], d.accents[6], METER_BEATS_MAX) == 0 && c.tone_sound == TONE_AUTO);
}

static void testBadFiles(void)
{
    Config c, d;
    configDefaults(&d);
    writeSettings("bpm=99999\na4=-3\nmeter=77\nsubdivision=0\ninstrument=-1\ntone_wave=x\nlight_delay=12345678901234\n"
                  "accent=1000\ncustom=40,45\naccents99=3\naccents3=9\naccents-1=3\nno equals\n=\nlanguage=../../x\n"
                  "background=a/b.png\nclick_volume=\nupdate_tag=../v9.9.9\nupdate_check=0\n");
    configLoad(&c, FOLDER);
    CHECK(c.bpm == METRO_BPM_MAX && c.a4 == TUNING_A4_MIN && c.beats == 4 && c.beat_unit == 4 && c.subdivision == 1);
    CHECK(c.instrument == 0 && c.tone_sound == TONE_AUTO && c.light_delay == LIGHT_DELAY_MAX && c.click_volume == 0);
    CHECK(c.accent == THEME_ACCENT_COUNT - 1 && memcmp(&c.custom, &d.custom, sizeof(c.custom)) == 0);
    CHECK(memcmp(c.accents, d.accents, sizeof(c.accents)) == 0 && !c.language[0] && !c.background[0]);
    CHECK(!c.update_tag[0] && !c.update_check);
    writeSettings("custom=40,45,999,50,55\nbeats=99\nbeat_unit=5\nbeats0=1\nbeats17=1\nbeats16=31112222222222222222222222222222\n");
    configLoad(&c, FOLDER);
    CHECK(memcmp(&c.custom, &d.custom, sizeof(c.custom)) == 0 && c.accents[16][15] == 2 && c.beats == 16 && c.beat_unit == 4);
    writeSettings("custom=40,41,42,43,44,45,46,47,48,49,50\n");
    configLoad(&c, FOLDER);
    CHECK(c.custom.count == TUNING_STRINGS_MAX && c.custom.notes[7] == 47);
    char text[4000];  // A line too long is dropped whole.
    memset(text, 'x', sizeof(text));
    memcpy(text, "background=", 11);
    strcpy(text + 3000, "bpm=50\nbpm=77\n");
    writeSettings(text);
    configLoad(&c, FOLDER);
    CHECK(c.bpm == 77 && !c.background[0]);
    for (int round = 0; round < 200; round++) {  // Noise.
        FILE *f = fopen(FOLDER "/settings.txt", "wb");
        for (int i = 0; f && i < 400; i++)
            fputc(rand() % 5 ? "accents0123456789=bpmeter_unit\n"[rand() % 31] : rand() % 256, f);
        if (f)
            fclose(f);
        configLoad(&c, FOLDER);
        CHECK(c.bpm >= METRO_BPM_MIN && c.bpm <= METRO_BPM_MAX && c.beats >= 1 && c.beats <= METER_BEATS_MAX && meterUnitValid(c.beat_unit));
        CHECK(c.custom.count >= TUNING_CUSTOM_MIN && c.custom.count <= TUNING_STRINGS_MAX);
    }
}

void testConfig(void)
{
    testRoundTrip();
    testOldFile();
    testBadFiles();
}

void testSettings(void)
{
    int seen[SETTING_COUNT] = {0};
    for (int p = 0; p < SETTINGS_PAGE_COUNT; p++) {
        SettingRow rows[SETTINGS_PAGE_MAX_ROWS];
        int count = settingsPageRows((SettingsPage)p, rows);
        CHECK(count > 0 && count < SETTINGS_PAGE_MAX_ROWS && settingsPageTitle((SettingsPage)p)[0]);
        for (int i = 0; i < count; i++)
            seen[rows[i]]++;
        if (p == SETTINGS_PAGE_MAIN)
            continue;
        SettingsPage opened, parent = settingPageParent((SettingsPage)p);
        CHECK(settingOpensPage(settingPageOpener((SettingsPage)p), &opened) && (int)opened == p);
        bool on_parent = false;  // Back goes to the page its opener is on.
        count = settingsPageRows(parent, rows);
        for (int i = 0; i < count; i++)
            on_parent |= rows[i] == settingPageOpener((SettingsPage)p);
        CHECK(on_parent);
    }
    for (int r = 0; r < SETTING_COUNT; r++) {
        CHECK(seen[r] == 1 && settingsRowLabel((SettingRow)r)[0] && settingsRowHelp((SettingRow)r)[0]);
        CHECK(!(settingsRowEditable((SettingRow)r) && settingsRowShown((SettingRow)r)));
    }
    SettingRow rows[SETTINGS_PAGE_MAX_ROWS];
    CHECK(settingsPageRows(SETTINGS_PAGE_COUNT, rows) == 0 && !settingsPageTitle((SettingsPage)-1)[0]);
    CHECK(!settingsRowLabel(SETTING_COUNT)[0] && !settingsRowHelp((SettingRow)-1)[0]);
    CHECK(settingPageParent((SettingsPage)99) == SETTINGS_PAGE_MAIN);
}

void testTouch(void)
{
    TouchTracker t;
    touchReset(&t);
    CHECK(touchUpdate(&t, true, 100, 100, 0).type == TOUCH_PRESS);
    CHECK(touchUpdate(&t, true, 105, 100, 1000).type == TOUCH_NONE);
    TouchEvent e = touchUpdate(&t, false, 0, 0, 2000);
    CHECK(e.type == TOUCH_TAP && e.x == 100 && e.y == 100);
    touchUpdate(&t, true, 100, 100, 0);
    e = touchUpdate(&t, true, 100, 60, 1000);
    CHECK(e.type == TOUCH_DRAG && e.dy == -40 && e.start_y == 100);
    CHECK(touchUpdate(&t, false, 0, 0, 2000).type == TOUCH_DRAG_END);
    touchUpdate(&t, true, 100, 100, 0);
    CHECK(touchUpdate(&t, false, 0, 0, TOUCH_TAP_MAX_NS + 1).type == TOUCH_NONE);  // Held: no tap.
}
