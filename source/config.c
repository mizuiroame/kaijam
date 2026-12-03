// SPDX-License-Identifier: MIT
#include "config.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "background.h"
#include "drone.h"
#include "gm.h"
#include "keys.h"
#include "metronome.h"
#include "synth.h"
#include "theme.h"

#define CONFIG_NAME "settings.txt"
#define PATH_MAX_LEN 600
#define LINE_MAX_LEN (CONFIG_BACKGROUND_MAX + 64)
#define BUFFER_LOW 480
#define BUFFER_SAFE 1024
#define BUFFER_LOWEST 240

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
    {"beats", offsetof(Config, beats), 1, METER_BEATS_MAX},
    {"beat_unit", offsetof(Config, beat_unit), 1, 16},
    {"subdivision", offsetof(Config, subdivision), 1, METRO_SUBDIVISION_MAX},
    {"cross", offsetof(Config, cross), 0, METRO_CROSS_MAX},
    {"trainer_on", offsetof(Config, trainer_on), 0, 1},
    {"trainer_to", offsetof(Config, trainer_to), METRO_BPM_MIN, METRO_BPM_MAX},
    {"trainer_step", offsetof(Config, trainer_step), 1, PRACTICE_STEP_MAX},
    {"trainer_every", offsetof(Config, trainer_every), 1, PRACTICE_EVERY_MAX},
    {"mute_on", offsetof(Config, mute_on), 0, 1},
    {"mute_play", offsetof(Config, mute_play), 1, PRACTICE_BARS_MAX},
    {"mute_bars", offsetof(Config, mute_bars), 1, PRACTICE_BARS_MAX},
    {"count_in", offsetof(Config, count_in), 0, 1},
    {"tone_note", offsetof(Config, tone_note), TUNING_NOTE_MIN, TUNING_NOTE_MAX},
    {"tone_sound", offsetof(Config, tone_sound), 0, TONE_SOUND_COUNT - 1},
    {"tone_chord", offsetof(Config, tone_chord), 0, DRONE_CHORDS - 1},
    {"inst_volume", offsetof(Config, inst_volume), 0, 100},
    {"midi_speed", offsetof(Config, midi_speed), 25, 200},
    {"midi_loop", offsetof(Config, midi_loop), 0, 1},
    {"dotted", offsetof(Config, dotted), 0, 1},
    {"piano_sound", offsetof(Config, piano_sound), 0, GM_SOUND_COUNT - 1},
    {"piano_octave", offsetof(Config, piano_octave), KEYS_OCTAVE_MIN, KEYS_OCTAVE_MAX},
    {"piano_sustain", offsetof(Config, piano_sustain), 0, 1},
    {"pads_kit", offsetof(Config, pads_kit), 0, 1},
};
#define INT_COUNT (sizeof(INTS) / sizeof(INTS[0]))

int configBufferFrames(int latency)
{
    return latency == LATENCY_SAFE ? BUFFER_SAFE : latency == LATENCY_LOWEST ? BUFFER_LOWEST : BUFFER_LOW;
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
    c->beats = METER_BEATS_DEFAULT;
    c->beat_unit = METER_UNIT_DEFAULT;
    c->subdivision = 1;
    c->trainer_to = 160;
    c->trainer_step = 5;
    c->trainer_every = 4;
    c->mute_play = 3;
    c->mute_bars = 1;
    c->tone_note = 69;
    c->inst_volume = 80;
    c->midi_speed = 100;
    c->piano_octave = 3;
    c->update_check = true;  // As the other Kai apps: off in Settings > About.
    c->custom = instrumentTuning(INSTRUMENT_GUITAR, NULL);
    for (int i = 1; i <= METER_BEATS_MAX; i++)
        meterAccents(i, c->accents[i]);
}

// "beats6=311211": the accents of 6 beats, a digit for each.
static void readAccents(Config *c, int beats, const char *value)
{
    if (beats < 1 || beats > METER_BEATS_MAX)
        return;
    for (int i = 0; i < beats && value[i] >= '0' && value[i] < '0' + METER_ACCENTS; i++)
        c->accents[beats][i] = (uint8_t)(value[i] - '0');
}

// What an older file has: the bar as one of the usual ones (meter), the
// accents of each of those apart (accents0 to accents9), and tone_wave.
typedef struct {
    bool has_meter, has_accents[METER_PRESETS];
    int meter;
    char accents[METER_PRESETS][METER_BEATS_MAX + 1];
    int wave;  // -1: none.
} OldConfig;

static void readOldAccents(OldConfig *old, int meter, const char *value)
{
    if (meter < 0 || meter >= METER_PRESETS)
        return;
    old->has_accents[meter] = true;
    snprintf(old->accents[meter], sizeof(old->accents[meter]), "%.*s", METER_BEATS_MAX, value);
}

// True if they aren't the ones that bar starts with: someone changed them.
static bool changedAccents(const OldConfig *old, int meter)
{
    uint8_t start[METER_BEATS_MAX];
    int beats = meterPreset(meter).beats;
    meterAccents(beats, start);
    for (int i = 0; i < beats; i++)
        if (old->accents[meter][i] != '0' + start[i])
            return true;
    return false;
}

// 6/4 and 6/8 share their accents now: those changed win, and those of the bar in use before any.
static void applyOld(Config *c, const OldConfig *old)
{
    for (int m = 0; m < METER_PRESETS; m++)
        if (old->has_accents[m] && changedAccents(old, m))
            readAccents(c, meterPreset(m).beats, old->accents[m]);
    if (old->has_meter) {
        Meter m = meterPreset(old->meter);
        c->beats = m.beats;
        c->beat_unit = m.unit;
        if (old->meter >= 0 && old->meter < METER_PRESETS && old->has_accents[old->meter])
            readAccents(c, m.beats, old->accents[old->meter]);
    }
    // Pure was what it started with: that's Automatic now. The others were chosen.
    static const int SOUNDS[] = {TONE_AUTO, TONE_SOFT, TONE_FORK};
    if (old->wave >= 0 && old->wave < (int)(sizeof(SOUNDS) / sizeof(SOUNDS[0])))
        c->tone_sound = SOUNDS[old->wave];
}

// True for a key that only an older file has.
static bool readOld(OldConfig *old, const char *key, const char *value)
{
    if (strcmp(key, "meter") == 0) {
        old->has_meter = true;
        old->meter = atoi(value);
    } else if (strcmp(key, "tone_wave") == 0) {
        old->wave = atoi(value);
    } else if (strncmp(key, "accents", 7) == 0 && key[7] >= '0' && key[7] <= '9') {
        readOldAccents(old, atoi(key + 7), value);
    } else {
        return false;
    }
    return true;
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

static void applyLine(Config *c, OldConfig *old, char *line)
{
    line[strcspn(line, "\r\n")] = '\0';
    char *eq = strchr(line, '=');
    if (!eq)
        return;
    *eq = '\0';
    const char *key = line, *value = eq + 1;
    if (readInt(c, key, value) || readOld(old, key, value))
        return;
    if (strcmp(key, "background") == 0 && strlen(value) < sizeof(c->background) && !strpbrk(value, "/\\"))
        strcpy(c->background, value);
    else if (strcmp(key, "clock24") == 0)
        c->clock_24h = strcmp(value, "0") != 0;
    else if (strcmp(key, "mic_asked") == 0)
        c->mic_asked = strcmp(value, "1") == 0;
    else if (strcmp(key, "custom") == 0)
        readCustom(c, value);
    else if (strcmp(key, "update_check") == 0)
        c->update_check = strcmp(value, "0") != 0;
    else if (strcmp(key, "update_checked") == 0)
        c->update_checked = strtoll(value, NULL, 10);
    else if (strcmp(key, "update_tag") == 0 && strlen(value) < sizeof(c->update_tag) && !strpbrk(value, "/\\"))
        strcpy(c->update_tag, value);
    else if (strncmp(key, "beats", 5) == 0 && key[5] >= '0' && key[5] <= '9')
        readAccents(c, atoi(key + 5), value);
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
    OldConfig old = {.wave = -1};
    char line[LINE_MAX_LEN];
    while (fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            // Too long: drop the whole line so its tail isn't read as a new one.
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n') {
            }
            continue;
        }
        applyLine(c, &old, line);
    }
    fclose(f);
    applyOld(c, &old);
    if (!meterUnitValid(c->beat_unit))
        c->beat_unit = METER_UNIT_DEFAULT;
}

static void writeLists(const Config *c, FILE *f)
{
    for (int beats = 1; beats <= METER_BEATS_MAX; beats++) {
        fprintf(f, "beats%d=", beats);
        for (int i = 0; i < beats; i++)
            fputc('0' + c->accents[beats][i], f);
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
    fprintf(f, "update_check=%d\nupdate_checked=%lld\n", c->update_check ? 1 : 0, c->update_checked);
    if (c->update_tag[0] && !strpbrk(c->update_tag, "\r\n"))
        fprintf(f, "update_tag=%s\n", c->update_tag);
    if (c->language[0] && !strpbrk(c->language, "\r\n"))
        fprintf(f, "language=%s\n", c->language);
    // A line break or a slash in the name would make another setting, or leave the folder.
    if (c->background[0] && !strpbrk(c->background, "\r\n/"))
        fprintf(f, "background=%s\n", c->background);
    bool written = !ferror(f);
    return fclose(f) == 0 && written;
}
