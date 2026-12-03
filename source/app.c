// SPDX-License-Identifier: MIT
// KaiJam's state from frame to frame: the tabs, buttons, touches, and saving.
#include "app.h"

#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "lang.h"
#include "liveinput.h"
#include "settings.h"
#include "ui_hit.h"

void appInit(App *app, const char *config_folder, Engine *engine, Tuner *tuner)
{
    memset(app, 0, sizeof(*app));
    snprintf(app->config_folder, sizeof(app->config_folder), "%s", config_folder);
    configLoad(&app->config, config_folder);
    app->engine = engine;
    app->tuner = tuner;
    app->tuner_string = TUNER_AUTO;
    app->in_focus = true;
    app->midi_open = app->midi_wanted = app->midi_current = app->midi_retired = -1;
    app->piano_focus = PIANO_KEYS;
    app->pads_focus = PADS_PADS;
    app->keys_button_note = -1;
    tapReset(&app->tap);
    beatLightReset(&app->light);
    appMetroSync(app);
    appKeysSync(app);
    appSetupsLoadList(app);
    appSetView(app, (View)app->config.start_view, 0);
}

void appExit(App *app)
{
    app->quit = true;
    appTunerClose(app);
    if (app->changed_ns)
        configSave(&app->config, app->config_folder);
    app->changed_ns = 0;
}

void appNotify(App *app, NoticeKind kind, const char *message, uint64_t now_ns)
{
    noticePush(&app->notices, kind, message, now_ns);
}

void appChanged(App *app, uint64_t now_ns)
{
    app->changed_ns = now_ns ? now_ns : 1;
}

static void saveSoon(App *app, uint64_t now_ns)
{
    if (!app->changed_ns || now_ns - app->changed_ns < SAVE_AFTER_NS)
        return;
    app->changed_ns = 0;
    if (!configSave(&app->config, app->config_folder))
        appNotify(app, NOTICE_ERROR, T("The settings couldn't be saved on the card."), now_ns);
}

void appSetView(App *app, View view, uint64_t now_ns)
{
    (void)now_ns;
    if (app->view != view && (app->view == VIEW_PIANO || app->view == VIEW_PADS))
        appKeysRelease(app);  // A held by the buttons, and what fingers hold, let go.
    app->view = view;
    if (view == VIEW_MIDI)
        appMidiList(app);  // Files put in since are seen.
    if (view != VIEW_TUNER)
        return;
    if (app->tone_on)
        appToneStop(app);  // The microphone would hear it.
    app->mic_failed = false;
    if (!app->config.mic_asked && !app->mic_declined) {
        app->overlay = OVERLAY_MIC;
        app->menu_cursor = MIC_ACCEPT;
    }
}

bool appSounding(const App *app)
{
    return app->metro_on || app->tone_on || app->midi_playing;
}

void appUpdate(App *app, uint64_t now_ns)
{
    bool away = app->last_frame_ns && now_ns - app->last_frame_ns > AWAY_NS;
    app->last_frame_ns = now_ns;
    if (away)
        appTunerClose(app);  // Paused meanwhile: what the microphone has is from before.
    uint64_t tap_ns;
    while (liveInputNextTap(&tap_ns))
        appMetroTap(app, tap_ns, now_ns);
    MetroPulse pulse;
    while (engineNextPulse(app->engine, &pulse)) {
        beatLightPush(&app->light, &pulse);
        app->metro_bars += app->metro_on && pulse.beat == 0 && pulse.sub == 0 && pulse.bar_number >= 0;
    }
    if (app->metro_on && !app->metro_started_ns && app->metro_bars > 0)
        app->metro_started_ns = now_ns;  // From bar 1, after a count-in.
    appTunerUpdate(app, now_ns);
    appMidiUpdate(app, now_ns);
    appKeysUpdate(app);
    appUpdatesTick(app, now_ns);
    saveSoon(app, now_ns);
    app->notice_count = noticeVisible(&app->notices, now_ns, app->notice_views);
}

void appHandleButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    if (!pressed)
        return;
    if (app->overlay != OVERLAY_NONE) {
        appHandleOverlay(app, pressed, now_ns);
        return;
    }
    if (pressed & HidNpadButton_Plus) {
        appOpenMenu(app);
        return;
    }
    if (pressed & HidNpadButton_Minus)
        appMetroToggle(app);
    if (pressed & (HidNpadButton_ZL | HidNpadButton_ZR)) {
        int delta = pressed & HidNpadButton_ZR ? 1 : VIEW_COUNT - 1;
        appSetView(app, (View)(((int)app->view + delta) % VIEW_COUNT), now_ns);
        return;
    }
    switch (app->view) {
    case VIEW_METRONOME: appMetroButtons(app, pressed, now_ns); break;
    case VIEW_TONES: appTonesButtons(app, pressed, now_ns); break;
    case VIEW_PIANO:
    case VIEW_PADS: appKeysButtons(app, pressed, now_ns); break;
    case VIEW_MIDI: appMidiButtons(app, pressed, now_ns); break;
    default: appTunerButtons(app, pressed, now_ns); break;
    }
}

// --- Touch ---

static void tapMetronome(App *app, const HitRegion *r, uint64_t now_ns)
{
    static const struct {
        HitKind kind;
        MetroControl control;
    } FOCUS[] = {{HIT_BPM_STEP, METRO_TEMPO}, {HIT_BEAT, METRO_ACCENTS}, {HIT_BAR_BEATS, METRO_NUMERATOR},
                 {HIT_BAR_UNIT, METRO_DENOMINATOR}, {HIT_BAR_PRESET, METRO_USUAL}, {HIT_SUBDIVISION, METRO_SUBDIVISION},
                 {HIT_PRACTICE, METRO_PRACTICE}, {HIT_METRO_COUNT, METRO_COUNT}};
    for (size_t i = 0; i < sizeof(FOCUS) / sizeof(FOCUS[0]); i++)
        if (FOCUS[i].kind == r->kind)
            app->metro_focus = FOCUS[i].control;  // The ring goes where the finger was.
    switch (r->kind) {
    case HIT_BPM_STEP: appMetroSetBpm(app, app->config.bpm + r->arg, now_ns); break;
    case HIT_BEAT:
        app->accents_cursor = r->arg;
        appMetroAccent(app, r->arg, now_ns);
        break;
    case HIT_BAR_BEATS: appMetroBeats(app, r->arg, now_ns); break;
    case HIT_BAR_UNIT: appMetroUnit(app, r->arg, now_ns); break;
    case HIT_BAR_PRESET: appMetroPreset(app, r->arg, now_ns); break;
    case HIT_SUBDIVISION: appMetroSubdivision(app, r->arg, now_ns); break;
    case HIT_PRACTICE: appMetroPractice(app, r->arg, now_ns); break;
    case HIT_METRO_COUNT: appMetroDotted(app, now_ns); break;
    case HIT_TAP_TEMPO:
        if (!app->live_taps)  // Else it was counted when the finger came down.
            appMetroTap(app, now_ns, now_ns);
        break;
    default: break;
    }
}

static void tapNotes(App *app, const HitRegion *r, uint64_t now_ns)
{
    static const struct {
        HitKind kind;
        TonesControl control;
    } FOCUS[] = {{HIT_NOTE, TONES_NOTE}, {HIT_NOTE_STEP, TONES_NOTE}, {HIT_OCTAVE, TONES_OCTAVE}, {HIT_STRING, TONES_STRINGS},
                 {HIT_CUSTOM_NOTE, TONES_STRING_NOTE}, {HIT_WAVE, TONES_SOUND}, {HIT_CHORD, TONES_CHORD},
                 {HIT_A4, TONES_A4}};
    for (size_t i = 0; i < sizeof(FOCUS) / sizeof(FOCUS[0]); i++)
        if (FOCUS[i].kind == r->kind)
            app->tones_focus = FOCUS[i].control;
    Tuning t = appTuning(app);
    switch (r->kind) {
    case HIT_NOTE: appToneSetNote(app, tuningNoteOfClass(app->config.tone_note, r->arg), now_ns); break;
    case HIT_NOTE_STEP: appToneSetNote(app, app->config.tone_note + r->arg, now_ns); break;
    case HIT_OCTAVE: {
        int note = app->config.tone_note + r->arg * 12;
        if (note == tuningClampNote(note))
            appToneSetNote(app, note, now_ns);
        break;
    }
    case HIT_STRING:  // Plays it, or stops it if it's the one playing.
        if (r->arg >= t.count)
            break;
        if (app->tone_on && appToneString(app) == r->arg) {
            appToneStop(app);
            break;
        }
        appToneSetString(app, r->arg, now_ns);
        if (!app->tone_on)
            appToneToggle(app);
        break;
    case HIT_CUSTOM_NOTE: appCustomNote(app, r->arg, now_ns); break;
    case HIT_TONE_PLAY: appToneToggle(app); break;
    case HIT_WAVE: appToneSound(app, r->arg, now_ns); break;
    case HIT_CHORD: appToneChord(app, r->arg, now_ns); break;
    case HIT_A4: appSetA4(app, app->config.a4 + r->arg, now_ns); break;
    default: break;
    }
}

static void tapMidi(App *app, const HitRegion *r, uint64_t now_ns)
{
    static const struct {
        HitKind kind;
        MidiControl control;
    } FOCUS[] = {{HIT_MIDI_FILE, MIDI_TAB_FILES}, {HIT_MIDI_SEEK, MIDI_TAB_POSITION}, {HIT_MIDI_SPEED, MIDI_TAB_SPEED},
                 {HIT_MIDI_LOOP, MIDI_TAB_LOOP}, {HIT_MIDI_CHANNEL, MIDI_TAB_CHANNELS}};
    for (size_t i = 0; i < sizeof(FOCUS) / sizeof(FOCUS[0]); i++)
        if (FOCUS[i].kind == r->kind)
            app->midi_focus = FOCUS[i].control;
    switch (r->kind) {
    case HIT_MIDI_FILE:
        if (r->arg == app->midi_open && appMidiSong(app))
            appMidiToggle(app);
        else
            appMidiOpen(app, r->arg, now_ns);
        break;
    case HIT_MIDI_PAGE: appMidiPage(app, r->arg); break;
    case HIT_MIDI_PLAY: appMidiToggle(app); break;
    case HIT_MIDI_RESTART: appMidiRestart(app); break;
    case HIT_MIDI_SKIP: appMidiSkip(app, r->arg); break;
    case HIT_MIDI_SEEK: appMidiSeekPermille(app, r->arg); break;
    case HIT_MIDI_SPEED: appMidiSpeed(app, r->arg, now_ns); break;
    case HIT_MIDI_LOOP: appMidiLoop(app, now_ns); break;
    case HIT_MIDI_CHANNEL: appMidiMute(app, r->arg); break;
    default: break;
    }
}

static void tapKeys(App *app, const HitRegion *r, uint64_t now_ns)
{
    switch (r->kind) {
    case HIT_KEY: appKeysTap(app, r->arg); break;
    case HIT_PIANO_SOUND:
        app->piano_focus = PIANO_SOUND;
        appPianoSound(app, r->arg, now_ns);
        break;
    case HIT_PIANO_OCTAVE:
        app->piano_focus = PIANO_OCTAVE;
        appPianoOctave(app, r->arg, now_ns);
        break;
    case HIT_PIANO_SUSTAIN:
        app->piano_focus = PIANO_SUSTAIN;
        appPianoSustain(app, now_ns);
        break;
    case HIT_PADS_KIT:
        app->pads_focus = PADS_KIT;
        appPadsKit(app, now_ns);
        break;
    default: break;
    }
}

static void tapOverlay(App *app, const HitRegion *r, uint64_t now_ns)
{
    switch (r->kind) {
    case HIT_MENU_ITEM: appChooseMenuItem(app, r->arg, now_ns); break;
    case HIT_SETTING:
        // A tap picks a choice, a tap on the picked one steps it; the others act at once.
        if (settingsRowEditable((SettingRow)r->arg) && app->settings_cursor != r->arg)
            app->settings_cursor = r->arg;
        else {
            app->settings_cursor = r->arg;
            appActivateSetting(app, r->arg, now_ns);
        }
        break;
    case HIT_SETTING_STEP:
        app->settings_cursor = r->arg / 2;
        appChangeSetting(app, r->arg / 2, r->arg % 2 ? 1 : -1, now_ns);
        break;
    case HIT_SETTINGS_BACK: appSettingsBack(app); break;
    case HIT_SETUP_ROW: appSetupsTapRow(app, r->arg, now_ns); break;
    case HIT_SETUP_ACTION: appSetupsAction(app, (SetupsAction)r->arg, now_ns); break;
    case HIT_OVERLAY_OUT: appHandleOverlay(app, HidNpadButton_B, now_ns); break;
    default: break;
    }
}

bool appTap(App *app, int x, int y, uint64_t now_ns)
{
    const HitRegion *r = uiHitFind(x, y);
    if (!r)
        return false;
    if (r->kind == HIT_NOTICE) {
        noticeDismiss(&app->notices, (uint64_t)r->arg, now_ns);
        return true;
    }
    if (uiHitIsOverlayTarget(r->kind) != (app->overlay != OVERLAY_NONE))
        return false;  // From the last frame, before a panel opened or closed.
    switch (r->kind) {
    case HIT_TAB: appSetView(app, (View)r->arg, now_ns); break;
    case HIT_MENU_BUTTON: appOpenMenu(app); break;
    case HIT_METRO_PLAY: appMetroToggle(app); break;
    case HIT_INSTRUMENT:
        appSetInstrument(app, r->arg, now_ns);
        if (app->view == VIEW_TUNER) {
            app->tuner_focus = TUNER_INSTRUMENT;
            appTunerSetString(app, TUNER_AUTO);
        } else {
            app->tones_focus = TONES_INSTRUMENT;
        }
        break;
    case HIT_TUNER_STRING:
        app->tuner_focus = TUNER_STRINGS;
        appTunerSetString(app, r->arg);
        break;
    case HIT_TUNER_ACTION: appTunerAction(app, now_ns); break;
    default:
        tapMetronome(app, r, now_ns);
        tapNotes(app, r, now_ns);
        tapMidi(app, r, now_ns);
        tapKeys(app, r, now_ns);
        tapOverlay(app, r, now_ns);
        break;
    }
    return true;
}

void appHandleTouch(App *app, bool touching, int x, int y, uint64_t now_ns)
{
    TouchEvent e = touchUpdate(&app->touch, touching, x, y, now_ns);
    if (e.type == TOUCH_TAP) {
        appTap(app, e.x, e.y, now_ns);
    } else if (e.type == TOUCH_DRAG) {
        const HitRegion *start = uiHitFind(e.start_x, e.start_y);
        if (start && start->kind == HIT_BPM && app->overlay == OVERLAY_NONE)
            appMetroDrag(app, e.dx, now_ns);
    } else if (e.type == TOUCH_PRESS) {
        app->drag_bpm = 0;
    }
}
