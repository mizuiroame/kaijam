// SPDX-License-Identifier: MIT
// The MIDI tab: the files of the midi folder, and the song playing. A song
// is read on the app's thread and handed to the engine whole; the one it
// had before is freed only once the engine says it no longer has it.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "approot.h"
#include "buttons.h"
#include "lang.h"

#define SPEED_MIN 25   // Percent.
#define SPEED_MAX 200
#define SPEED_STEP 5
#define SKIP_SECONDS 10
#define NUDGE_SECONDS 5
#define US_PER_SECOND 1000000ull
#define PAGE_ROWS 10
#define MIDI_FOLDER "midi"
#define SETTLE_FRAMES 2400  // Samples rendered after a command before what the engine says includes it.

static void send(App *app, EngineCommand c)
{
    engineSend(app->engine, ENGINE_FROM_APP, &c);
    app->midi_commands++;
    app->midi_sent_frame = atomic_load_explicit(&app->engine->frame, memory_order_relaxed);
}

void appMidiFolder(const App *app, char *out, size_t size)
{
    snprintf(out, size, "%s/" MIDI_FOLDER, app->config_folder);
}

void appMidiList(App *app)
{
    char folder[CONFIG_FOLDER_MAX + 8];
    appMidiFolder(app, folder, sizeof(folder));
    if (!midiListRead(&app->midi_files, folder))
        appRootMakeFolder(folder);  // Made, for the files to go in.
    if (app->midi_cursor >= app->midi_files.count)
        app->midi_cursor = app->midi_files.count ? app->midi_files.count - 1 : 0;
    if (app->midi_open >= app->midi_files.count)
        app->midi_open = -1;
}

const MidiSong *appMidiSong(const App *app)
{
    return app->midi_current >= 0 ? &app->midi_songs[app->midi_current] : NULL;
}

uint64_t appMidiPosition(const App *app)
{
    const MidiSong *song = appMidiSong(app);
    uint64_t frame = atomic_load_explicit(&app->engine->frame, memory_order_relaxed);
    if (!song || atomic_load_explicit(&app->engine->song, memory_order_acquire) != song ||
        frame < app->midi_seek_frame + SETTLE_FRAMES)
        return app->midi_seek_us;  // The engine hasn't taken it yet: where it was asked to be.
    return atomic_load_explicit(&app->engine->song_us, memory_order_relaxed);
}

static const char *loadError(MidiError err, bool too_big)
{
    if (too_big || err == MIDI_TOO_BIG)
        return T("That file is too big: MIDI files of up to 4 MB are played.");
    switch (err) {
    case MIDI_NOT_MIDI: return T("That file isn't a MIDI file.");
    case MIDI_NO_NOTES: return T("That MIDI file has no notes to play.");
    case MIDI_NO_MEMORY: return T("There isn't memory enough for that file.");
    default: return T("That file couldn't be read.");
    }
}

// A slot for a new song: neither the engine's nor the one it's letting go.
static int freeSlot(const App *app)
{
    for (int i = 0; i < 2; i++)
        if (i != app->midi_current && i != app->midi_retired)
            return i;
    return -1;
}

static bool readInto(App *app, int file, MidiSong *song, uint64_t now_ns)
{
    char folder[CONFIG_FOLDER_MAX + 8];
    appMidiFolder(app, folder, sizeof(folder));
    size_t size;
    bool too_big;
    uint8_t *data = midiListLoad(folder, app->midi_files.names[file], MIDI_FILE_MAX, &size, &too_big);
    if (!data && !too_big) {
        appNotify(app, NOTICE_ERROR, T("That file couldn't be read."), now_ns);
        return false;
    }
    MidiError err = data ? midiParse(data, size, song) : MIDI_TOO_BIG;
    free(data);
    if (err != MIDI_OK) {
        appNotify(app, NOTICE_ERROR, loadError(err, too_big), now_ns);
        return false;
    }
    if (song->cut || song->broken)
        appNotify(app, NOTICE_INFO, T("Part of that file couldn't be read: the rest plays."), now_ns);
    return true;
}

static void sendSettings(App *app)
{
    send(app, (EngineCommand){.type = ENGINE_SONG_SPEED, .value = (float)app->config.midi_speed / 100.0f});
    send(app, (EngineCommand){.type = ENGINE_SONG_LOOP, .id = app->config.midi_loop});
    send(app, (EngineCommand){.type = ENGINE_SONG_MUTE, .id = app->midi_muted});
}

void appMidiOpen(App *app, int file, uint64_t now_ns)
{
    if (file < 0 || file >= app->midi_files.count)
        return;
    app->midi_cursor = file;
    int slot = freeSlot(app);
    if (slot < 0) {  // The engine still has both: it's opened once it lets one go.
        app->midi_wanted = file;
        return;
    }
    app->midi_wanted = -1;
    if (!readInto(app, file, &app->midi_songs[slot], now_ns))
        return;
    app->midi_retired = app->midi_current;
    app->midi_current = slot;
    app->midi_open = file;
    app->midi_muted = 0;
    app->midi_channel = 0;
    app->midi_seek_us = 0;
    app->midi_seek_frame = atomic_load_explicit(&app->engine->frame, memory_order_relaxed);
    app->midi_playing = true;
    send(app, (EngineCommand){.type = ENGINE_SONG, .song = &app->midi_songs[slot]});
    sendSettings(app);
    send(app, (EngineCommand){.type = ENGINE_SONG_PLAY});
}

void appMidiToggle(App *app)
{
    if (!appMidiSong(app))
        return;
    app->midi_playing = !app->midi_playing;
    send(app, (EngineCommand){.type = app->midi_playing ? ENGINE_SONG_PLAY : ENGINE_SONG_PAUSE});
}

static void seekTo(App *app, int64_t us)
{
    const MidiSong *song = appMidiSong(app);
    if (!song)
        return;
    us = us < 0 ? 0 : us > (int64_t)song->length_us ? (int64_t)song->length_us : us;
    app->midi_seek_us = (uint64_t)us;
    send(app, (EngineCommand){.type = ENGINE_SONG_SEEK, .at = (uint64_t)us});
    app->midi_seek_frame = app->midi_sent_frame;
}

void appMidiRestart(App *app)
{
    seekTo(app, 0);
}

void appMidiSkip(App *app, int seconds)
{
    seekTo(app, (int64_t)appMidiPosition(app) + (int64_t)seconds * (int64_t)US_PER_SECOND);
}

void appMidiSeekPermille(App *app, int permille)
{
    const MidiSong *song = appMidiSong(app);
    if (song)
        seekTo(app, (int64_t)(song->length_us / 1000 * (uint64_t)(permille < 0 ? 0 : permille > 1000 ? 1000 : permille)));
}

void appMidiSpeed(App *app, int delta, uint64_t now_ns)
{
    int speed = app->config.midi_speed + delta * SPEED_STEP;
    speed = speed < SPEED_MIN ? SPEED_MIN : speed > SPEED_MAX ? SPEED_MAX : speed;
    if (speed == app->config.midi_speed)
        return;
    app->config.midi_speed = speed;
    send(app, (EngineCommand){.type = ENGINE_SONG_SPEED, .value = (float)speed / 100.0f});
    appChanged(app, now_ns);
}

void appMidiLoop(App *app, uint64_t now_ns)
{
    app->config.midi_loop = !app->config.midi_loop;
    send(app, (EngineCommand){.type = ENGINE_SONG_LOOP, .id = app->config.midi_loop});
    appChanged(app, now_ns);
}

void appMidiMute(App *app, int channel)
{
    if (channel < 0 || channel >= MIDI_CHANNELS)
        return;
    app->midi_channel = channel;
    app->midi_muted ^= (uint16_t)(1u << channel);
    send(app, (EngineCommand){.type = ENGINE_SONG_MUTE, .id = app->midi_muted});
}

void appMidiPage(App *app, int delta)
{
    int last = app->midi_files.count - 1, at = app->midi_cursor + delta * PAGE_ROWS;
    app->midi_cursor = at < 0 ? 0 : at > last ? (last < 0 ? 0 : last) : at;
}

// The next channel of the song's, or the one before.
static void stepChannel(App *app, int delta)
{
    const MidiSong *song = appMidiSong(app);
    if (!song || !song->channels)
        return;
    int c = app->midi_channel;
    do
        c = (c + delta + MIDI_CHANNELS) % MIDI_CHANNELS;
    while (!(song->channels >> c & 1u));
    app->midi_channel = c;
}

static void stepFile(App *app, int delta)
{
    int count = app->midi_files.count;
    if (count > 0)
        app->midi_cursor = (app->midi_cursor + delta + count) % count;
}

static void moveFocus(App *app, int delta)
{
    if (!appMidiSong(app)) {  // Only the list until a song is open.
        app->midi_focus = MIDI_TAB_FILES;
        return;
    }
    app->midi_focus = (MidiControl)(((int)app->midi_focus + delta + MIDI_TAB_CONTROLS) % MIDI_TAB_CONTROLS);
}

// Up and down on the list go from file to file; past its first or last file
// they go on to the song's controls (or round the list, if none is open).
static void upDown(App *app, int delta)
{
    int at = app->midi_cursor + delta;
    if (app->midi_focus == MIDI_TAB_FILES && at >= 0 && at < app->midi_files.count) {
        app->midi_cursor = at;
        return;
    }
    if (app->midi_focus == MIDI_TAB_FILES && !appMidiSong(app)) {
        stepFile(app, delta);
        return;
    }
    moveFocus(app, delta);
}

static void change(App *app, int delta, uint64_t now_ns)
{
    switch (app->midi_focus) {
    case MIDI_TAB_POSITION: appMidiSkip(app, delta * NUDGE_SECONDS); break;
    case MIDI_TAB_SPEED: appMidiSpeed(app, delta, now_ns); break;
    case MIDI_TAB_LOOP: appMidiLoop(app, now_ns); break;
    case MIDI_TAB_CHANNELS: stepChannel(app, delta); break;
    default: stepFile(app, delta); break;
    }
}

static void pressA(App *app, uint64_t now_ns)
{
    if (app->midi_focus == MIDI_TAB_FILES) {
        if (app->midi_open == app->midi_cursor && appMidiSong(app))
            appMidiToggle(app);
        else
            appMidiOpen(app, app->midi_cursor, now_ns);
    } else if (app->midi_focus == MIDI_TAB_CHANNELS) {
        appMidiMute(app, app->midi_channel);
    } else {
        appMidiToggle(app);
    }
}

void appMidiButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (pressed & BUTTONS_UP)
        upDown(app, -1);
    if (pressed & BUTTONS_DOWN)
        upDown(app, 1);
    if (pressed & BUTTONS_RIGHT)
        change(app, 1, now_ns);
    if (pressed & BUTTONS_LEFT)
        change(app, -1, now_ns);
    if (pressed & HidNpadButton_A)
        pressA(app, now_ns);
    if (pressed & HidNpadButton_B)
        app->midi_focus = MIDI_TAB_FILES;
    if (pressed & HidNpadButton_Y)
        appMidiRestart(app);
    if (pressed & HidNpadButton_X)
        appMidiLoop(app, now_ns);
    if (pressed & HidNpadButton_L)
        appMidiSkip(app, -SKIP_SECONDS);
    if (pressed & HidNpadButton_R)
        appMidiSkip(app, SKIP_SECONDS);
}

void appMidiUpdate(App *app, uint64_t now_ns)
{
    const MidiSong *in_use = atomic_load_explicit(&app->engine->song, memory_order_acquire);
    int retired = app->midi_retired;
    if (retired >= 0 && in_use != &app->midi_songs[retired]) {
        midiFree(&app->midi_songs[retired]);
        app->midi_retired = -1;
    }
    if (app->midi_wanted >= 0 && app->midi_retired < 0)
        appMidiOpen(app, app->midi_wanted, now_ns);
    const MidiSong *song = appMidiSong(app);
    uint64_t frame = atomic_load_explicit(&app->engine->frame, memory_order_relaxed);
    bool engine_has = song && in_use == song && frame >= app->midi_sent_frame + SETTLE_FRAMES;
    if (engine_has && app->midi_playing && !atomic_load(&app->engine->song_playing) &&
        atomic_load(&app->engine->song_us) >= song->length_us)
        app->midi_playing = false;  // It came to its end.
    if (app->midi_focus != MIDI_TAB_FILES && !song)
        app->midi_focus = MIDI_TAB_FILES;
}

void appMidiFree(App *app)
{
    for (int i = 0; i < 2; i++)
        midiFree(&app->midi_songs[i]);
    app->midi_current = app->midi_retired = -1;
}
