// SPDX-License-Identifier: MIT
#include "config.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "background.h"
#include "metronome.h"
#include "synth.h"
#include "theme.h"

#define CONFIG_NAME "settings.txt"
#define PATH_MAX_LEN 600
#define LINE_MAX_LEN (CONFIG_BACKGROUND_MAX + 64)
#define BUFFER_LOW 480
#define BUFFER_SAFE 1024

// The settings that are a number: their key, place and range.
typedef struct {
    const char *key;
    size_t offset;
    int lo, hi;
} IntKey;

static const IntKey INTS[] = {
    {"accent", offsetof(Config, accent), 0, THEME_ACCENT_COUNT - 1},
    {"background_blur", offsetof(Config, background_blur), 0, BLUR_COUNT - 1},
    {"start_view", offsetof(Config, start_view), 0, START_COUNT - 1},
    {"latency", offsetof(Config, latency), 0, LATENCY_COUNT - 1},
    {"click_sound", offsetof(Config, click_sound), 0, CLICK_COUNT - 1},
    {"click_volume", offsetof(Config, click_volume), 0, 100},
    {"tone_volume", offsetof(Config, tone_volume), 0, 100},
    {"light_delay", offsetof(Config, light_delay), LIGHT_DELAY_MIN, LIGHT_DELAY_MAX},
    {"a4", offsetof(Config, a4), TUNING_A4_MIN, TUNING_A4_MAX},
    {"calibration", offsetof(Config, calibration), -TUNING_CALIBRATION_MAX, TUNING_CALIBRATION_MAX},
    {"note_names", offsetof(Config, note_names), 0, NOTES_COUNT - 1},
    {"instrument", offsetof(Config, instrument), 0, INSTRUMENT_COUNT - 1},
    {"bpm", offsetof(Config, bpm), METRO_BPM_MIN, METRO_BPM_MAX},
    {"meter", offsetof(Config, meter), 0, METER_COUNT - 1},
    {"subdivision", offsetof(Config, subdivision), 1, METRO_SUBDIVISION_MAX},
    {"tone_note", offsetof(Config, tone_note), TUNING_NOTE_MIN, TUNING_NOTE_MAX},
    {"tone_wave", offsetof(Config, tone_wave), 0, WAVE_COUNT - 1},
};
#define INT_COUNT (sizeof(INTS) / sizeof(INTS[0]))

int configBufferFrames(int latency)
{
    return latency == LATENCY_SAFE ? BUFFER_SAFE : BUFFER_LOW;
}

void configDefaults(Config *c)
{
    memset(c, 0, sizeof(*c));
    c->background_blur = BLUR_MEDIUM;
    c->clock_24h = true;
    c->click_volume = 80;
    c->tone_volume = 70;
    c->a4 = 440;
    c->instrument = INSTRUMENT_GUITAR;
    c->bpm = 120;
    c->meter = METER_DEFAULT;
    c->subdivision = 1;
    c->tone_note = 69;
    c->custom = instrumentTuning(INSTRUMENT_GUITAR, NULL);
    for (int i = 0; i < METER_COUNT; i++)
        meterAccents(i, c->accents[i]);
}

// "accents3=3111": meter 3's, a digit for each beat.
static void readAccents(Config *c, int meter, const char *value)
{
    if (meter < 0 || meter >= METER_COUNT)
        return;
    for (int i = 0; i < METER_BEATS_MAX && value[i] >= '0' && value[i] < '0' + METER_ACCENTS; i++)
        c->accents[meter][i] = (uint8_t)(value[i] - '0');
}

// "custom=40,45,50,55": notes. Fewer than there must be, or one out of range: as it was.
static void readCustom(Config *c, const char *value)
{
    Tuning t = {0};
    while (*value && t.count < TUNING_STRINGS_MAX) {
        char *end;
        long note = strtol(value, &end, 10);
        if (end == value || note < TUNING_NOTE_MIN || note > TUNING_NOTE_MAX)
            return;
        t.notes[t.count++] = (int)note;
        value = *end == ',' ? end + 1 : end;
    }
    if (t.count >= TUNING_CUSTOM_MIN)
        c->custom = t;
}

static bool readInt(Config *c, const char *key, const char *value)
{
    for (size_t i = 0; i < INT_COUNT; i++) {
        if (strcmp(key, INTS[i].key) != 0)
            continue;
        long v = strtol(value, NULL, 10);
        v = v < INTS[i].lo ? INTS[i].lo : v > INTS[i].hi ? INTS[i].hi : v;
        memcpy((char *)c + INTS[i].offset, &(int){(int)v}, sizeof(int));
        return true;
    }
    return false;
}

static void applyLine(Config *c, char *line)
{
    line[strcspn(line, "\r\n")] = '\0';
    char *eq = strchr(line, '=');
    if (!eq)
        return;
    *eq = '\0';
    const char *key = line, *value = eq + 1;
    if (readInt(c, key, value))
        return;
    if (strcmp(key, "background") == 0 && strlen(value) < sizeof(c->background) && !strpbrk(value, "/\\"))
        strcpy(c->background, value);
    else if (strcmp(key, "clock24") == 0)
        c->clock_24h = strcmp(value, "0") != 0;
    else if (strcmp(key, "mic_asked") == 0)
        c->mic_asked = strcmp(value, "1") == 0;
    else if (strcmp(key, "custom") == 0)
        readCustom(c, value);
    else if (strncmp(key, "accents", 7) == 0 && key[7] >= '0' && key[7] <= '9')
        readAccents(c, atoi(key + 7), value);
    else if (strcmp(key, "language") == 0 && strlen(value) < sizeof(c->language) && !strpbrk(value, "/\\"))
        strcpy(c->language, value);  // An id, or a name in the lang folder: never a path.
}

void configLoad(Config *c, const char *folder)
{
    configDefaults(c);
    char path[PATH_MAX_LEN];
    snprintf(path, sizeof(path), "%s/%s", folder, CONFIG_NAME);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[LINE_MAX_LEN];
    while (fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            // Too long: drop the whole line so its tail isn't read as a new one.
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n') {
            }
            continue;
        }
        applyLine(c, line);
    }
    fclose(f);
}

static void writeLists(const Config *c, FILE *f)
{
    for (int m = 0; m < METER_COUNT; m++) {
        fprintf(f, "accents%d=", m);
        for (int i = 0; i < meterBeats(m); i++)
            fputc('0' + c->accents[m][i], f);
        fputc('\n', f);
    }
    fprintf(f, "custom=");
    for (int i = 0; i < c->custom.count; i++)
        fprintf(f, "%s%d", i ? "," : "", c->custom.notes[i]);
    fputc('\n', f);
}

bool configSave(const Config *c, const char *folder)
{
    char path[PATH_MAX_LEN];
    mkdir(folder, 0777);
    snprintf(path, sizeof(path), "%s/%s", folder, CONFIG_NAME);
    FILE *f = fopen(path, "w");
    if (!f)
        return false;
    for (size_t i = 0; i < INT_COUNT; i++) {
        int v;
        memcpy(&v, (const char *)c + INTS[i].offset, sizeof(int));
        fprintf(f, "%s=%d\n", INTS[i].key, v);
    }
    fprintf(f, "clock24=%d\nmic_asked=%d\n", c->clock_24h ? 1 : 0, c->mic_asked ? 1 : 0);
    writeLists(c, f);
    if (c->language[0] && !strpbrk(c->language, "\r\n"))
        fprintf(f, "language=%s\n", c->language);
    // A line break or a slash in the name would make another setting, or leave the folder.
    if (c->background[0] && !strpbrk(c->background, "\r\n/"))
        fprintf(f, "background=%s\n", c->background);
    bool written = !ferror(f);
    return fclose(f) == 0 && written;
}
