// The preview's MIDI tab: the empty folder, a list of files, a song playing,
// each control by button and by touch, a song changed while one plays, a
// broken file, and a song played to its end.
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "buttons.h"
#include "midi_build.h"
#include "preview.h"

#define MIDI_FILES_MADE 14

static MidiBuild g_file;

// A tune of notes on two channels and drums, seconds long.
static void makeSong(int seconds, int program)
{
    MidiBuild *m = &g_file;
    mbHeader(m, 1, 2, 96);
    mbTrack(m);
    mbName(m, "Practice tune");
    mbTempo(m, 0, 500000);
    mbEndTrack(m);
    mbTrack(m);
    mbEvent(m, 0, 0xC0, (uint8_t)program, 0);
    mbEvent(m, 0, 0xC1, 32, 0);
    for (int beat = 0; beat < seconds * 2; beat++) {
        mbEvent(m, 0, 0x90, (uint8_t)(60 + beat % 8), 90);
        mbEvent(m, 0, 0x91, (uint8_t)(36 + beat % 4), 90);
        mbEvent(m, 0, 0x99, beat % 2 ? 38 : 36, 100);
        mbEvent(m, 90, 0x80, (uint8_t)(60 + beat % 8), 0);
        mbEvent(m, 0, 0x81, (uint8_t)(36 + beat % 4), 0);
        mbEvent(m, 6, 0x89, beat % 2 ? 38 : 36, 0);
    }
    mbEndTrack(m);
}

static void writeFile(const char *name, const void *data, size_t size)
{
    char path[256];
    snprintf(path, sizeof(path), CONFIG "/midi/%s", name);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(data, 1, size, f) != size)
        problem("FILE", path, "can't be written");
    if (f)
        fclose(f);
}

static void makeFiles(void)
{
    static const char *const NAMES[MIDI_FILES_MADE] = {
        "Blues in A.mid", "Etude 2.mid", "Waltz.midi", "Bossa.mid", "Canon.mid", "Drums only.mid", "Folk song.mid",
        "Hymn.mid", "Jig.mid", "March.mid", "Minuet.mid", "Reel.mid", "Scale practice.mid", "Song with words.kar"};
    for (int i = 0; i < MIDI_FILES_MADE; i++) {
        makeSong(i == 1 ? 3 : 40, i * 8);
        writeFile(NAMES[i], g_file.bytes, g_file.size);
    }
    writeFile("Broken.mid", "MThd\0\0\0\6\0\1\0\1\0\x60MTrk\0\0\0\4\0\x3C\x40\x00", 26);
    writeFile("notes.txt", "not a song", 10);
}

static int fileIndex(const char *name)
{
    for (int i = 0; i < g_app.midi_files.count; i++)
        if (strcmp(g_app.midi_files.names[i], name) == 0)
            return i;
    problem("FLOW", name, "isn't in the list");
    return 0;
}

static void controls(void)
{
    arrows("the song's tempo", HIT_MIDI_SPEED);
    sameBoth("repeat, by X", HIT_MIDI_LOOP, 1, HidNpadButton_X);
    expect(tap(HIT_MIDI_CHANNEL, 1) && g_app.midi_muted == 2 && g_app.midi_focus == MIDI_TAB_CHANNELS,
           "a tap on channel 2 silences it");
    press(HidNpadButton_A);
    expect(g_app.midi_muted == 0, "A on it brings it back");
    press(HidNpadButton_Right);
    press(HidNpadButton_A);
    expect(g_app.midi_channel == 9 && g_app.midi_muted == 1u << 9, "right: the drums' channel, A silences it");
    render("midi_channels");
    press(HidNpadButton_A);
    expect(tap(HIT_MIDI_PLAY, 0) && !g_app.midi_playing, "a tap on Pause");
    press(HidNpadButton_B);
    press(HidNpadButton_A);
    expect(g_app.midi_focus == MIDI_TAB_FILES && g_app.midi_playing, "B: the files; A on the one playing plays again");
    press(HidNpadButton_Y);
    expect(g_app.midi_seek_us == 0, "Y: from the start");
    press(HidNpadButton_R);
    expect(g_app.midi_seek_us == 10000000, "R: 10 seconds on");
    expect(tap(HIT_MIDI_SKIP, 10) && g_app.midi_seek_us == 20000000, "and the > button too");
    press(HidNpadButton_L);
    expect(g_app.midi_seek_us == 10000000, "L: 10 back");
    expect(tap(HIT_MIDI_SEEK, 550) && g_app.midi_seek_us == 22000000 && g_app.midi_focus == MIDI_TAB_POSITION,
           "a tap on the bar, past its middle");
    press(HidNpadButton_Left);
    expect(g_app.midi_seek_us == 17000000, "left on the bar: 5 seconds back");
    press(HidNpadButton_Y);
    expect(g_app.midi_seek_us == 0, "Y: from the start");
    expect(tap(HIT_MIDI_SKIP, 10) && tap(HIT_MIDI_RESTART, 0) && g_app.midi_seek_us == 0, "and its button");
    int last = g_app.midi_files.count - 1;
    g_app.midi_focus = MIDI_TAB_FILES;
    g_app.midi_cursor = 0;
    press(HidNpadButton_Up);
    expect(g_app.midi_focus == MIDI_TAB_CHANNELS, "up from the first file: the song's last control");
    for (int i = 0; i < 4; i++)
        press(HidNpadButton_Up);
    expect(g_app.midi_focus == MIDI_TAB_FILES && g_app.midi_cursor == 0, "and up through them, back to the list");
    g_app.midi_cursor = last;
    press(HidNpadButton_StickLDown);
    expect(g_app.midi_focus == MIDI_TAB_POSITION, "down from the last file: the song's place");
    press(HidNpadButton_StickRUp);
    expect(g_app.midi_focus == MIDI_TAB_FILES && g_app.midi_cursor == last, "up: the list again, on the same file");
    expect(g_app.midi_muted == 0 && g_app.midi_seek_us == 0, "moving about changed nothing of the song");
    g_app.midi_cursor = g_app.midi_open;
}

// The list by buttons: the d-pad and both sticks, left and right as up and
// down, file by file (on the console they did nothing the owner could see).
static void listByButtons(void)
{
    static const struct {
        uint64_t next, back;
        const char *what;
    } WAYS[] = {{HidNpadButton_Right, HidNpadButton_Left, "right and left on the list: the next file and back"},
                {HidNpadButton_Down, HidNpadButton_Up, "down and up on the list: the next file and back"},
                {HidNpadButton_StickLRight, HidNpadButton_StickLLeft, "the left stick, sideways"},
                {HidNpadButton_StickLDown, HidNpadButton_StickLUp, "the left stick, up and down"},
                {HidNpadButton_StickRRight, HidNpadButton_StickRLeft, "the right stick, sideways"},
                {HidNpadButton_StickRDown, HidNpadButton_StickRUp, "the right stick, up and down"}};
    int count = g_app.midi_files.count;
    expect(g_app.midi_focus == MIDI_TAB_FILES && g_app.midi_cursor == 0 && count > 11, "the list starts on its first file");
    for (size_t i = 0; i < sizeof(WAYS) / sizeof(WAYS[0]); i++) {
        press(WAYS[i].next);
        bool on = g_app.midi_cursor == 1;
        press(WAYS[i].back);
        expect(on && g_app.midi_cursor == 0, WAYS[i].what);
    }
    press(HidNpadButton_Up);
    expect(g_app.midi_cursor == count - 1 && g_app.midi_focus == MIDI_TAB_FILES,
           "up from the first file, none open: the last one");
    press(HidNpadButton_Down);
    expect(g_app.midi_cursor == 0, "and down from it: the first again");
    for (int i = 0; i < 12; i++)
        press(HidNpadButton_Down);
    render("midi_list_down");  // The list scrolls with the ring.
    press(HidNpadButton_A);
    frames(2);
    expect(g_app.midi_open == 12 && g_app.midi_playing, "A plays the file the buttons went to");
    expect(tap(HIT_MIDI_FILE, 12) && !g_app.midi_playing, "a tap on it pauses it");
    g_app.midi_cursor = 0;
}

static void changeSongs(void)
{
    const MidiSong *first = appMidiSong(&g_app);
    int bossa = fileIndex("Bossa.mid"), etude = fileIndex("Etude 2.mid");
    expect(tap(HIT_MIDI_FILE, bossa) && g_app.midi_open == bossa && appMidiSong(&g_app) != first,
           "another file, by touch");
    expect(g_app.midi_retired >= 0, "the first is kept while the engine has it");
    g_app.midi_cursor = etude;
    press(HidNpadButton_A);
    expect(g_app.midi_wanted == etude, "a third, at once: it waits for a free song");
    frames(3);
    expect(g_app.midi_open == etude && g_app.midi_wanted == -1, "and opens once the engine lets one go");
    frames(3);
    expect(g_app.midi_retired == -1 && atomic_load(&g_engine.song) == appMidiSong(&g_app), "the others are freed");
    g_app.config.midi_loop = 1;
    appMidiLoop(&g_app, g_now);  // Off, as the engine has it.
    g_app.config.midi_speed = 195;
    appMidiSpeed(&g_app, 1, g_now);
    for (int i = 0; i < 400 && g_app.midi_playing; i++)
        frame(16);
    expect(!g_app.midi_playing, "a song of 3 s ends, and says so");
    render("midi_ended");
    press(HidNpadButton_A);
    frames(10);
    expect(g_app.midi_playing && atomic_load(&g_engine.song_playing), "A on it plays it again from the start");
}

static void brokenFile(void)
{
    int broken = -1;
    for (int i = 0; i < g_app.midi_files.count; i++)
        if (strcmp(g_app.midi_files.names[i], "Broken.mid") == 0)
            broken = i;
    expect(broken >= 0 && g_app.midi_files.count == MIDI_FILES_MADE + 1, "the list has every song, and no other file");
    const MidiSong *before = appMidiSong(&g_app);
    expect(tap(HIT_MIDI_PAGE, 1) || g_app.midi_cursor > 0, "a page down, by touch");
    g_app.notices = (Notices){0};
    appMidiOpen(&g_app, broken, g_now);
    expect(appMidiSong(&g_app) == before && g_app.notices.count == 1, "a broken file: said, and the song goes on");
    renderNotice("midi_broken");
}

void previewMidi(void)
{
    char folder[300];
    snprintf(folder, sizeof(folder), "rm -rf %s/midi", CONFIG);
    if (system(folder) != 0)
        problem("FILE", "midi", "can't be emptied");
    press(HidNpadButton_ZL);
    expect(g_app.view == VIEW_MIDI, "ZL from the Metronome: MIDI, the last tab");
    render("midi_empty");
    makeFiles();
    appSetView(&g_app, VIEW_MIDI, g_now);
    render("midi_list");
    listByButtons();
    press(HidNpadButton_A);
    frames(2);
    expect(g_app.midi_playing && g_app.midi_open == 0 && atomic_load(&g_engine.song_playing), "A plays the first file");
    expect(atomic_load(&g_engine.inst_voices_on) > 0, "and it's heard");
    expect(appSounding(&g_app), "the console stays awake while it plays");
    render("midi_playing");
    g_app.midi_cursor = g_app.midi_files.count - 1;
    press(HidNpadButton_Down);
    expect(g_app.midi_focus == MIDI_TAB_POSITION, "down from the last file: the song's place");
    g_app.midi_cursor = 0;
    render("midi_position");
    controls();
    changeSongs();
    brokenFile();
    press(HidNpadButton_ZR);
    frames(2);
    expect(g_app.view == VIEW_METRONOME && atomic_load(&g_engine.song_playing), "the song goes on in other tabs");
    appSetView(&g_app, VIEW_MIDI, g_now);
    expect(tap(HIT_MIDI_FILE, g_app.midi_open) && !g_app.midi_playing, "a tap on the file playing pauses it");
    frames(2);
    g_app.config.midi_speed = 100;
    g_app.config.midi_loop = 0;
    appSetView(&g_app, VIEW_METRONOME, g_now);
}
