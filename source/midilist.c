// SPDX-License-Identifier: MIT
#include "midilist.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define PATH_MAX_LEN 768

bool midiListIsMidi(const char *name)
{
    static const char *const ENDS[] = {".mid", ".midi", ".kar"};
    size_t n = strlen(name);
    for (size_t i = 0; i < sizeof(ENDS) / sizeof(ENDS[0]); i++) {
        size_t e = strlen(ENDS[i]);
        if (n > e && strcasecmp(name + n - e, ENDS[i]) == 0)
            return true;
    }
    return false;
}

static int byName(const void *a, const void *b)
{
    return strcasecmp(a, b);
}

static bool isFile(const char *folder, const char *name)
{
    char path[PATH_MAX_LEN];
    struct stat st;
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

bool midiListRead(MidiList *list, const char *folder)
{
    list->count = 0;
    list->more = false;
    DIR *dir = opendir(folder);
    if (!dir)
        return false;
    struct dirent *e;
    while ((e = readdir(dir)) != NULL) {
        if (e->d_name[0] == '.' || !midiListIsMidi(e->d_name) || strlen(e->d_name) >= MIDI_NAME_MAX)
            continue;
        if (list->count == MIDI_LIST_MAX) {
            list->more = true;
            break;
        }
        if (isFile(folder, e->d_name))
            snprintf(list->names[list->count++], MIDI_NAME_MAX, "%s", e->d_name);
    }
    closedir(dir);
    qsort(list->names, (size_t)list->count, MIDI_NAME_MAX, byName);
    return true;
}

uint8_t *midiListLoad(const char *folder, const char *name, size_t most, size_t *size, bool *too_big)
{
    char path[PATH_MAX_LEN];
    *size = 0;
    *too_big = false;
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t *data = NULL;
    long length = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (length < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    *too_big = (unsigned long)length > most;
    if (!*too_big && (data = malloc(length ? (size_t)length : 1)) != NULL &&
        fread(data, 1, (size_t)length, f) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(f);
    if (data)
        *size = (size_t)length;
    return data;
}

void midiListShownName(const char *name, char *out, size_t size)
{
    snprintf(out, size, "%s", name);
    char *dot = strrchr(out, '.');
    if (dot && dot != out && midiListIsMidi(out))
        *dot = '\0';
}
