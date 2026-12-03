// Saved setups: a metronome's tempo, bar, accents and subdivision with a
// name, kept in order (a set list) on the card; bad files don't break it.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "config.h"
#include "metronome.h"
#include "setups.h"

#define FOLDER TMP_ROOT "/setups"

static Setup named(const char *name, int bpm)
{
    Config c;
    configDefaults(&c);
    c.bpm = bpm;
    c.beats = 7;
    c.beat_unit = 8;
    c.subdivision = 2;
    c.accents[7][3] = METER_SILENT;
    Setup s = setupFromConfig(&c);
    setupSetName(&s, name);
    return s;
}

static void testFromAndTo(void)
{
    Setup s = named("Blues in G", 96);
    Config c;
    configDefaults(&c);
    setupApply(&s, &c);
    CHECK(c.bpm == 96 && c.beats == 7 && c.beat_unit == 8 && c.subdivision == 2 && c.accents[7][3] == METER_SILENT);
    CHECK(c.accents[4][0] == METER_STRONG);  // Other bars' accents stay.
    CHECK(strcmp(s.name, "Blues in G") == 0);
    char line[64];
    setupSummary(&s, line, sizeof(line));
    CHECK(strcmp(line, "\xEE\x80\x83" " = 96  ·  7/8") == 0);
    // Dotted counting goes with the setup, and old lines without it count the bar's note.
    c.beats = 6, c.beat_unit = 8, c.dotted = 1, c.bpm = 60;
    Setup d = setupFromConfig(&c);
    CHECK(d.dotted == 1);
    setupSummary(&d, line, sizeof(line));
    CHECK(strcmp(line, "\xEE\x80\x87" " = 60  ·  6/8") == 0);
    c.dotted = 0;
    setupApply(&d, &c);
    CHECK(c.dotted == 1);
    // Names: nothing of an older one left after the end (it would be saved and compared).
    setupSetName(&s, "a much longer name");
    setupSetName(&s, "short");
    Setup fresh = s;
    memset(fresh.name, 0, sizeof(fresh.name));
    strcpy(fresh.name, "short");
    CHECK(memcmp(&fresh, &s, sizeof(s)) == 0);
    // Cut to fit, no line breaks or separators, never empty.
    setupSetName(&s, "a|b\nc\rd");
    CHECK(strcmp(s.name, "a b c d") == 0);
    setupSetName(&s, "   ");
    CHECK(s.name[0] && strcmp(s.name, "   ") != 0);
    char lng[200];
    memset(lng, 'x', sizeof(lng) - 1);
    lng[sizeof(lng) - 1] = '\0';
    setupSetName(&s, lng);
    CHECK(strlen(s.name) == SETUP_NAME_MAX);
}

static void testList(void)
{
    SetupList list = {0};
    for (int i = 0; i < SETUPS_MAX; i++) {
        char name[16];
        snprintf(name, sizeof(name), "Song %d", i + 1);
        CHECK(setupsAdd(&list, named(name, 60 + i)));
    }
    CHECK(list.count == SETUPS_MAX && !setupsAdd(&list, named("one more", 100)));  // Full.
    setupsMove(&list, 0, 1);  // Down a place.
    CHECK(!strcmp(list.items[0].name, "Song 2") && !strcmp(list.items[1].name, "Song 1"));
    setupsMove(&list, 0, -1);  // The first can't go up.
    CHECK(!strcmp(list.items[0].name, "Song 2"));
    setupsMove(&list, SETUPS_MAX - 1, 1);  // Nor the last down.
    CHECK(list.items[SETUPS_MAX - 1].bpm == 60 + SETUPS_MAX - 1);
    setupsRemove(&list, 0);
    CHECK(list.count == SETUPS_MAX - 1 && !strcmp(list.items[0].name, "Song 1"));
    setupsRemove(&list, 99);  // Nothing there.
    setupsRemove(&list, -1);
    CHECK(list.count == SETUPS_MAX - 1);

    // Kept on the card, in order.
    CHECK(setupsSave(&list, FOLDER));
    SetupList back;
    setupsLoad(&back, FOLDER);
    CHECK(back.count == list.count && memcmp(back.items, list.items, sizeof(Setup) * (size_t)list.count) == 0);
    setupsLoad(&back, TMP_ROOT "/nowhere");
    CHECK(back.count == 0);
    CHECK(!setupsSave(&list, "/proc/nowhere/kaijam"));
}

static void writeFile(const char *text)
{
    FILE *f = fopen(FOLDER "/setups.txt", "w");
    CHECK(f != NULL);
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

static void testBadFiles(void)
{
    SetupList list;
    writeFile("setup=Fast|999|0|3|9|3111x\nsetup=|120|4|4|1|3111\nnonsense\nsetup=Ok|80|3|4|1|311\nsetup=Short|80\n");
    setupsLoad(&list, FOLDER);
    CHECK(list.count == 3);
    CHECK(list.items[0].bpm == 300 && list.items[0].beats == 1 && list.items[0].unit == 4 && list.items[0].subdivision == 4);
    CHECK(list.items[1].name[0]);  // Empty name: one is given.
    CHECK(!strcmp(list.items[2].name, "Ok") && list.items[2].beats == 3 && list.items[2].accents[0] == METER_STRONG);
    CHECK(list.items[2].dotted == 0);
    writeFile("setup=Jig|60|6|8|3|300200|0|1\nsetup=Old jig|180|6|8|3|300200|0\nsetup=Odd|60|6|8|3|300200|0|7\n");
    setupsLoad(&list, FOLDER);
    CHECK(list.count == 3 && list.items[0].dotted == 1 && list.items[1].dotted == 0 && list.items[2].dotted == 0);
    CHECK(setupsSave(&list, FOLDER));
    SetupList again;
    setupsLoad(&again, FOLDER);
    CHECK(again.count == 3 && again.items[0].dotted == 1 && again.items[1].dotted == 0);
    srand(7);
    for (int round = 0; round < 300; round++) {  // Random bytes: nothing breaks, all within range.
        FILE *f = fopen(FOLDER "/setups.txt", "w");
        for (int i = 0; i < 2000; i++)
            fputc(rand() % 4 ? "setup=|0123456789ab\n"[rand() % 20] : rand() % 256, f);
        fclose(f);
        setupsLoad(&list, FOLDER);
        CHECK(list.count >= 0 && list.count <= SETUPS_MAX);
        for (int i = 0; i < list.count; i++) {
            const Setup *s = &list.items[i];
            CHECK(s->name[0] && strlen(s->name) <= SETUP_NAME_MAX && !strpbrk(s->name, "|\r\n"));
            CHECK(s->bpm >= METRO_BPM_MIN && s->bpm <= METRO_BPM_MAX && s->beats >= 1 && s->beats <= METER_BEATS_MAX);
            CHECK(meterUnitValid(s->unit) && s->subdivision >= 1 && s->subdivision <= METRO_SUBDIVISION_MAX);
            for (int b = 0; b < METER_BEATS_MAX; b++)
                CHECK(s->accents[b] < METER_ACCENTS);
        }
    }
}

void testSetups(void)
{
    if (system("mkdir -p " FOLDER) != 0)
        return;
    testFromAndTo();
    testList();
    testBadFiles();
}
