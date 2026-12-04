// SPDX-License-Identifier: MIT
// State of the application shared by input handling (app*.c) and drawing (ui*.c).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "audio_out.h"
#include "background.h"
#include "beatlight.h"
#include "config.h"
#include "engine.h"
#include "mic.h"
#include "keys.h"
#include "midifile.h"
#include "midilist.h"
#include "notice.h"
#include "setups.h"
#include "sysinfo.h"
#include "taptempo.h"
#include "touch.h"
#include "tuner.h"

typedef enum {
    VIEW_METRONOME,
    VIEW_TONES,
    VIEW_TUNER,
    VIEW_PIANO,
    VIEW_PADS,
    VIEW_MIDI,
    VIEW_COUNT,
} View;

// A panel over the view. Only it takes input.
typedef enum {
    OVERLAY_NONE,
    OVERLAY_MENU,
    OVERLAY_EXIT,
    OVERLAY_SETTINGS,
    OVERLAY_ABOUT,
    OVERLAY_MIC,  // The Tuner's notice about the microphone, before it's ever opened.
    OVERLAY_SETUPS,  // Saved setups (+ menu).
} Overlay;

typedef enum {
    MENU_SETTINGS,
    MENU_SETUPS,
    MENU_EXIT,  // Asks "Exit KaiJam?".
    MENU_COUNT,
} MenuItem;

typedef enum {
    EXIT_CONFIRM,
    EXIT_CANCEL,
    EXIT_COUNT,
} ExitItem;

typedef enum {
    MIC_ACCEPT,
    MIC_LATER,
    MIC_COUNT,
} MicItem;

// The controls of each tab, in the order up and down go through them. Left
// and right change the one with the ring.
typedef enum {
    METRO_TEMPO,
    METRO_ACCENTS,      // Left and right pick a beat; A changes it.
    METRO_NUMERATOR,
    METRO_DENOMINATOR,
    METRO_USUAL,        // The usual time signatures.
    METRO_SUBDIVISION,
    METRO_PRACTICE,     // The speed trainer (practice.h).
    METRO_COUNT,        // What the tempo counts: a compound bar's notes or its dotted ones; skipped otherwise.
    METRO_CONTROLS,
} MetroControl;

typedef enum {
    TONES_NOTE,
    TONES_INSTRUMENT,
    TONES_STRINGS,      // If the instrument has them.
    TONES_STRING_NOTE,  // Of My tuning.
    TONES_OCTAVE,
    TONES_SOUND,
    TONES_CHORD,        // The drone: the note alone, with its fifth, or a chord.
    TONES_A4,
    TONES_CONTROLS,
} TonesControl;

typedef enum {
    TUNER_STRINGS,      // If the instrument has them.
    TUNER_INSTRUMENT,
    TUNER_CONTROLS,
} TunerControl;

typedef enum {
    MIDI_TAB_FILES,         // Up, down, left and right pick a file; A plays it.
    MIDI_TAB_POSITION,      // Left and right: 5 seconds back or on.
    MIDI_TAB_SPEED,
    MIDI_TAB_LOOP,
    MIDI_TAB_CHANNELS,  // Left and right pick a channel; A silences it or not.
    MIDI_TAB_CONTROLS,
} MidiControl;

typedef enum {
    PIANO_SOUND,
    PIANO_OCTAVE,
    PIANO_SUSTAIN,
    PIANO_KEYS,  // Left and right pick a key; A plays it while it's held.
    PIANO_CONTROLS,
} PianoControl;

typedef enum {
    PADS_KIT,
    PADS_PADS,  // Left and right pick a pad; A hits it.
    PADS_CONTROLS,
} PadsControl;

#define KEYS_LATENCIES 32  // Touches to sound measured, the last ones kept.

// What can be done in Saved setups, on the row picked (0 is "Save the current one").
typedef enum {
    SETUPS_CHOOSE,    // A: save, or load the one picked.
    SETUPS_RENAME,    // Y.
    SETUPS_TAKE_OUT,  // X, twice.
    SETUPS_UP,        // L: a place up in the list.
    SETUPS_DOWN,      // R.
    SETUPS_BACK,      // B: to the + menu.
    SETUPS_ACTIONS,
} SetupsAction;

typedef enum {
    REACH_HEARD,
    REACH_FAINT,
    REACH_HARDLY,
} ToneReach;

#define CONFIG_FOLDER_MAX 512
#define TONE_ID 1                       // The engine's id for the Tones tab's tone (and the next ones, a chord's).
#define TUNER_AUTO -1                   // No string chosen: any of the instrument's (or any note).
#define MIC_SETTLE_NS 300000000ull      // In the Tuner this long before the microphone opens.
#define SAVE_AFTER_NS 1500000000ull     // Settings are saved this long after the last change.
#define AWAY_NS 700000000ull            // Frames this far apart: KaiJam was paused (HOME, sleep).

typedef struct {
    View view;
    Config config;
    char config_folder[CONFIG_FOLDER_MAX];
    Engine *engine;
    bool sound_ready;         // There's a sound output.

    // The metronome.
    bool metro_on;
    MetroControl metro_focus;  // With the ring.
    int accents_cursor;       // The beat picked, for its accent.
    TapTempo tap;
    bool live_taps;           // The live input's thread counts the taps.
    BeatLight light;
    float drag_bpm;           // What's left of a beat per minute from a drag.
    int metro_bars;           // Bars begun since it started (their first pulse rendered), not a count-in's.
    uint64_t metro_started_ns;  // When bar 1 began; 0 until then.

    // Tones.
    bool tone_on;
    TonesControl tones_focus;
    int tone_string;          // The string chosen, when two have the same note.

    // The tuner.
    Tuner *tuner;
    TunerControl tuner_focus;
    int tuner_string;         // Of the instrument, or TUNER_AUTO.
    TunerReading reading;     // The last one,
    bool frozen;              // or the one A kept.
    uint64_t tuner_since_ns;  // When the Tuner could first listen; 0 if it can't now.
    bool mic_declined;        // "Not now" to the notice: until A asks again.
    bool mic_failed;
    bool in_focus;            // KaiJam is in front (main.c).
    MicStatus mic_last;       // The last time it was open, for the diagnostics.

    // MIDI files: the list of the midi folder, and two songs, so one can be
    // read while the engine still plays the other (it's freed once it doesn't).
    MidiList midi_files;
    int midi_cursor;          // The file picked.
    int midi_open;            // The file of the song playing, or -1.
    int midi_wanted;          // A file to open once a song is free, or -1.
    MidiControl midi_focus;
    MidiSong midi_songs[2];
    int midi_current;         // The song the engine has, or -1;
    int midi_retired;         // and the one it had, until it lets it go; or -1.
    bool midi_playing;        // Asked to play (it stops by itself at the end).
    uint64_t midi_seek_us;    // The last place asked for.
    uint64_t midi_sent_frame; // The engine's sample when the last command was sent,
    uint64_t midi_seek_frame; // and the last place asked for.
    unsigned midi_commands;   // Sent to the engine so far.
    uint16_t midi_muted;      // The song's channels not heard.
    int midi_channel;         // The channel picked.

    // Piano and Pads. Fingers play them in the live input's thread; the
    // buttons and, if that thread couldn't start, taps play them here.
    PianoControl piano_focus;
    PadsControl pads_focus;
    int piano_cursor;         // A key, from the first (0 to 24).
    int pads_cursor;          // A pad, from the top left.
    int keys_button_note;     // The note A holds, or -1;
    int keys_button_channel;  // on this channel.
    unsigned keys_sent;       // Notes sent from here.
    int keys_latency_us[KEYS_LATENCIES];  // Touch to sound, the last ones measured;
    int keys_latency_count;   // how many there are,
    int keys_latency_next;    // and where the next goes.

    // Saved setups.
    SetupList setups;
    int setups_cursor;        // 0: "Save the current one"; i + 1: setups.items[i].
    int setups_armed;         // The setup X asked about, or -1.

    // Panels.
    Overlay overlay;
    int menu_cursor;
    int settings_page, settings_cursor;
    char backgrounds[BACKGROUND_MAX_IMAGES][BACKGROUND_NAME_MAX];  // The images there were when Settings opened.
    size_t background_count;

    uint64_t last_frame_ns;
    uint64_t changed_ns;      // The last change not saved yet; 0 if none.
    SysInfo sys;
    TouchTracker touch;
    unsigned update_seen;     // The update check's last change shown (updatefetch.h).
    bool update_manual;       // Asked with A in About: its answer is said, whatever it is.
    Notices notices;
    NoticeView notice_views[NOTICE_STACK + 1];
    int notice_count;
    bool quit;
} App;

// engine and tuner: kept by the caller, ready to use.
void appInit(App *app, const char *config_folder, Engine *engine, Tuner *tuner);
// Before leaving: the microphone closed, settings saved.
void appExit(App *app);
// Once per frame, before drawing.
void appUpdate(App *app, uint64_t now_ns);
void appNotify(App *app, NoticeKind kind, const char *message, uint64_t now_ns);
// A setting changed: it's saved soon.
void appChanged(App *app, uint64_t now_ns);

// Buttons pressed this frame (with auto-repeat), and touch input.
void appHandleButtons(App *app, uint64_t pressed, uint64_t now_ns);
void appHandleTouch(App *app, bool touching, int x, int y, uint64_t now_ns);
// What a tap at (x, y) does, against the last frame's targets. False if nothing is there.
bool appTap(App *app, int x, int y, uint64_t now_ns);
void appSetView(App *app, View view, uint64_t now_ns);
// True while something sounds: the console stays awake.
bool appSounding(const App *app);

// app_metro.c
void appMetroSync(App *app);  // Everything about it, to the engine.
void appMetroToggle(App *app);
void appMetroSetBpm(App *app, int bpm, uint64_t now_ns);
void appMetroBeats(App *app, int delta, uint64_t now_ns);
void appMetroUnit(App *app, int delta, uint64_t now_ns);
void appMetroPreset(App *app, int delta, uint64_t now_ns);
void appMetroSubdivision(App *app, int delta, uint64_t now_ns);
void appMetroDotted(App *app, uint64_t now_ns);
void appMetroAccent(App *app, int beat, uint64_t now_ns);
// The Practice control's next mode, or the one before.
void appMetroPractice(App *app, int delta, uint64_t now_ns);
// The practice settings changed: to the engine, from its next bar.
void appMetroSendPractice(App *app);
void appMetroTap(App *app, uint64_t tap_ns, uint64_t now_ns);
void appMetroButtons(App *app, uint64_t pressed, uint64_t now_ns);
// The finger moved the tempo by dx pixels (right: faster).
void appMetroDrag(App *app, int dx, uint64_t now_ns);
// The beat lit now. False if none.
bool appMetroBeat(const App *app, uint64_t now_ns, BeatShown *out);

// app_tones.c
Tuning appTuning(const App *app);
// The string that the tone's note is, or -1.
int appToneString(const App *app);
void appToneToggle(App *app);
void appToneStop(App *app);
// The tone as the settings have it now, if it sounds.
void appToneSync(App *app);
void appToneSetNote(App *app, int note, uint64_t now_ns);
// One of the instrument's strings.
void appToneSetString(App *app, int string, uint64_t now_ns);
// Its ToneWave now: the one chosen, or what Automatic gives its note.
int appToneWaveNow(const App *app);
// How the console's speaker gives it, by its note and its sound.
ToneReach appToneReach(const App *app);
void appToneSound(App *app, int delta, uint64_t now_ns);
void appToneChord(App *app, int delta, uint64_t now_ns);
void appSetA4(App *app, int a4, uint64_t now_ns);
void appSetInstrument(App *app, int delta, uint64_t now_ns);
// The chosen string of My tuning, a semitone up or down. False if there's none.
bool appCustomNote(App *app, int delta, uint64_t now_ns);
// False for a control the instrument doesn't have.
bool appTonesHas(const App *app, TonesControl control);
void appTonesButtons(App *app, uint64_t pressed, uint64_t now_ns);

// app_tuner.c
// Once per frame: opens or closes the microphone as it should be, and takes readings.
void appTunerUpdate(App *app, uint64_t now_ns);
void appTunerClose(App *app);
// A, or a tap on the screen's button: freezes, or asks to listen, or tries again.
void appTunerAction(App *app, uint64_t now_ns);
void appTunerSetString(App *app, int string);
void appTunerButtons(App *app, uint64_t pressed, uint64_t now_ns);
void appTunerChooseNotice(App *app, int item, uint64_t now_ns);
// What the reading says: its note (-1: none), the cents off it, and the string it is (-1: none).
int appTunerNote(const App *app, double *cents, int *string);

// app_settings.c
void appOpenMenu(App *app);
void appAskExit(App *app);
void appChooseMenuItem(App *app, int item, uint64_t now_ns);
void appOpenSettings(App *app);
void appSettingsBack(App *app);
void appHandleOverlay(App *app, uint64_t pressed, uint64_t now_ns);
void appStartLanguages(App *app);
void appChangeSetting(App *app, int row, int delta, uint64_t now_ns);
void appActivateSetting(App *app, int row, uint64_t now_ns);
void appSettingValue(const App *app, int row, char *out, size_t size);

// app_midi.c
void appMidiList(App *app);  // The midi folder's files, read again.
// Reads the file (an index of midi_files) and plays it.
void appMidiOpen(App *app, int file, uint64_t now_ns);
void appMidiToggle(App *app);
void appMidiRestart(App *app);
void appMidiSkip(App *app, int seconds);
void appMidiSeekPermille(App *app, int permille);
void appMidiSpeed(App *app, int delta, uint64_t now_ns);
void appMidiLoop(App *app, uint64_t now_ns);
void appMidiMute(App *app, int channel);
void appMidiPage(App *app, int delta);  // The list's cursor, a page up or down.
void appMidiButtons(App *app, uint64_t pressed, uint64_t now_ns);
// Once per frame: frees what the engine let go, opens what waits, sees the end.
void appMidiUpdate(App *app, uint64_t now_ns);
// The song playing (NULL if none), and where it is.
const MidiSong *appMidiSong(const App *app);
uint64_t appMidiPosition(const App *app);
void appMidiFolder(const App *app, char *out, size_t size);
// Once the sound has stopped, at exit: the songs freed.
void appMidiFree(App *app);

// app_keys.c
// The Piano's keys or the Pads as the screen has them now (kind KEYS_NONE elsewhere).
KeysLayout appKeysLayout(const App *app);
// The sound, octave, pedal and kit, to the engine.
void appKeysSync(App *app);
// Leaving the tab: every note lets go.
void appKeysRelease(App *app);
void appPianoSound(App *app, int delta, uint64_t now_ns);
void appPianoOctave(App *app, int delta, uint64_t now_ns);
void appPianoSustain(App *app, uint64_t now_ns);
void appPadsKit(App *app, uint64_t now_ns);
// A tap on a key or a pad (if the live thread doesn't play them): a short note.
void appKeysTap(App *app, int note);
void appKeysButtons(App *app, uint64_t pressed, uint64_t now_ns);
// The buttons held now: A let go ends its note.
void appKeysHeld(App *app, uint64_t held);
// The notes sounding by the buttons and by the fingers, as bits (two words).
void appKeysSounding(const App *app, uint64_t held[2]);
// Once per frame: the touch-to-sound times the engine answered.
void appKeysUpdate(App *app);
void appKeysLatencyValue(const App *app, char *out, size_t size);

// app_setups.c
void appSetupsLoadList(App *app);  // From the card, at the start.
void appOpenSetups(App *app);
void appSetupsAction(App *app, SetupsAction action, uint64_t now_ns);
// A tap on a row picks it; a tap on the picked one does what A does.
void appSetupsTapRow(App *app, int row, uint64_t now_ns);
void appSetupsButtons(App *app, uint64_t pressed, uint64_t now_ns);

// app_update.c: the daily look for a new version (Settings > About).
// nro_path: argv[0]. Asks GitHub now if it's on and a day has passed.
void appStartUpdates(App *app, const char *nro_path);
// Its download cancelled, its thread joined, the network stopped.
void appStopUpdates(void);
// Once per frame: says what it found.
void appUpdatesTick(App *app, uint64_t now_ns);
// A on "New version": looks now, or installs what was found.
void appUpdatesActivate(App *app, uint64_t now_ns);
void appUpdatesValue(const App *app, char *out, size_t size);
