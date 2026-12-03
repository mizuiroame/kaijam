// SPDX-License-Identifier: MIT
#include "setups.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "metronome.h"
#include "practice.h"

#define FILE_NAME "setups.txt"
#define PATH_MAX_LEN 600
#define LINE_MAX_LEN 256
#define DEFAULT_NAME "Setup"

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

Setup setupFromConfig(const Config *c)
{
    Setup s = {.bpm = c->bpm, .beats = c->beats, .unit = c->beat_unit, .subdivision = c->subdivision,
               .cross = c->cross, .dotted = c->dotted};
    memcpy(s.accents, c->accents[clamp(c->beats, 1, METER_BEATS_MAX)], METER_BEATS_MAX);
    snprintf(s.name, sizeof(s.name), "%s", DEFAULT_NAME);
    return s;
}

void setupApply(const Setup *s, Config *c)
{
    c->bpm = metroClampBpm(s->bpm);
    c->beats = clamp(s->beats, 1, METER_BEATS_MAX);
    c->beat_unit = meterUnitValid(s->unit) ? s->unit : METER_UNIT_DEFAULT;
    c->subdivision = clamp(s->subdivision, 1, METRO_SUBDIVISION_MAX);
    c->cross = clamp(s->cross, 0, METRO_CROSS_MAX);
    c->dotted = s->dotted ? 1 : 0;
    memcpy(c->accents[c->beats], s->accents, METER_BEATS_MAX);
}

void setupSetName(Setup *s, const char *name)
{
    size_t n = strlen(name);
    if (n > SETUP_NAME_MAX) {
        n = SETUP_NAME_MAX;
        while (n > 0 && ((unsigned char)name[n] & 0xC0) == 0x80)
            n--;  // Not in the middle of a character.
    }
    bool blank = true;
    memset(s->name, 0, sizeof(s->name));  // Nothing of an older name after the end.
    for (size_t i = 0; i < n; i++) {
        unsigned char ch = (unsigned char)name[i];
        s->name[i] = ch < 0x20 || ch == 0x7F || ch == '|' ? ' ' : (char)ch;
        blank = blank && s->name[i] == ' ';
    }
    s->name[n] = '\0';
    if (blank)
        snprintf(s->name, sizeof(s->name), "%s", DEFAULT_NAME);
}

void setupSummary(const Setup *s, char *out, size_t size)
{
    Config c;
    configDefaults(&c);
    setupApply(s, &c);
    char tempo[32];
    practiceTempoText(&c, s->bpm, tempo, sizeof(tempo));
    int used = snprintf(out, size, "%s  ·  %d/%d", tempo, s->beats, s->unit);
    int cross = practiceCross(&c);
    if (cross && used >= 0 && (size_t)used < size)
        snprintf(out + used, size - (size_t)used, "  ·  %d:%d", cross, practicePulses(&c));
}

bool setupsAdd(SetupList *list, Setup s)
{
    if (list->count >= SETUPS_MAX)
        return false;
    list->items[list->count++] = s;
    return true;
}

void setupsRemove(SetupList *list, int index)
{
    if (index < 0 || index >= list->count)
        return;
    memmove(&list->items[index], &list->items[index + 1], sizeof(Setup) * (size_t)(list->count - index - 1));
    list->count--;
}

void setupsMove(SetupList *list, int index, int delta)
{
    int to = index + delta;
    if (index < 0 || index >= list->count || to < 0 || to >= list->count)
        return;
    Setup kept = list->items[index];
    list->items[index] = list->items[to];
    list->items[to] = kept;
}

// "name|bpm|beats|unit|subdivision|accents|cross|dotted". False if one of the first six is missing.
static bool readLine(char *value, Setup *s)
{
    char *fields[8] = {0};
    for (int i = 0; i < 8 && value; i++) {
        fields[i] = value;
        char *bar = strchr(value, '|');
        if (i < 5 && !bar)
            return false;
        if (bar) {
            *bar = '\0';
            value = bar + 1;
        } else {
            value = NULL;
        }
    }
    memset(s, 0, sizeof(*s));
    setupSetName(s, fields[0]);
    s->bpm = metroClampBpm(atoi(fields[1]));
    s->beats = clamp(atoi(fields[2]), 1, METER_BEATS_MAX);
    s->unit = meterUnitValid(atoi(fields[3])) ? atoi(fields[3]) : METER_UNIT_DEFAULT;
    s->subdivision = clamp(atoi(fields[4]), 1, METRO_SUBDIVISION_MAX);
    s->cross = fields[6] ? clamp(atoi(fields[6]), 0, METRO_CROSS_MAX) : 0;
    s->dotted = fields[7] && atoi(fields[7]) == 1;
    meterAccents(s->beats, s->accents);
    for (int i = 0; i < s->beats && fields[5][i] >= '0' && fields[5][i] < '0' + METER_ACCENTS; i++)
        s->accents[i] = (uint8_t)(fields[5][i] - '0');
    return true;
}

void setupsLoad(SetupList *list, const char *folder)
{
    memset(list, 0, sizeof(*list));
    char path[PATH_MAX_LEN], line[LINE_MAX_LEN];
    snprintf(path, sizeof(path), "%s/%s", folder, FILE_NAME);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    while (list->count < SETUPS_MAX && fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) {  // Too long: the rest of it isn't a line of its own.
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n') {
            }
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        Setup s;
        if (strncmp(line, "setup=", 6) == 0 && readLine(line + 6, &s))
            list->items[list->count++] = s;
    }
    fclose(f);
}

bool setupsSave(const SetupList *list, const char *folder)
{
    char path[PATH_MAX_LEN];
    mkdir(folder, 0777);
    snprintf(path, sizeof(path), "%s/%s", folder, FILE_NAME);
    FILE *f = fopen(path, "w");
    if (!f)
        return false;
    for (int i = 0; i < list->count; i++) {
        const Setup *s = &list->items[i];
        fprintf(f, "setup=%s|%d|%d|%d|%d|", s->name, s->bpm, s->beats, s->unit, s->subdivision);
        for (int b = 0; b < s->beats && b < METER_BEATS_MAX; b++)
            fputc('0' + (s->accents[b] < METER_ACCENTS ? s->accents[b] : METER_NORMAL), f);
        fprintf(f, "|%d|%d\n", s->cross, s->dotted);
    }
    bool written = !ferror(f);
    return fclose(f) == 0 && written;
}
