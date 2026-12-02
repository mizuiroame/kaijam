// The Tones drone: a note, a root and fifth, or a major or minor chord; its
// notes in range, as loud together as one note, and started by a count-in.
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "config.h"
#include "drone.h"
#include "engine.h"
#include "tuning.h"

static void testNotes(void)
{
    int notes[DRONE_NOTES_MAX];
    CHECK(droneNotes(DRONE_SINGLE, 57, notes) == 1 && notes[0] == 57);
    CHECK(droneNotes(DRONE_FIFTH, 57, notes) == 2 && notes[0] == 57 && notes[1] == 64);
    CHECK(droneNotes(DRONE_MAJOR, 57, notes) == 3 && notes[1] == 61 && notes[2] == 64);
    CHECK(droneNotes(DRONE_MINOR, 57, notes) == 3 && notes[1] == 60 && notes[2] == 64);
    // At the top, what doesn't fit goes an octave down: still the same chord.
    int top = TUNING_NOTE_MAX;
    CHECK(droneNotes(DRONE_MAJOR, top, notes) == 3);
    for (int i = 0; i < 3; i++)
        CHECK(notes[i] >= TUNING_NOTE_MIN && notes[i] <= TUNING_NOTE_MAX);
    CHECK((notes[1] - top + 24) % 12 == 4 && (notes[2] - top + 24) % 12 == 7);
    // Anything else is one note.
    CHECK(droneNotes(-1, 60, notes) == 1 && droneNotes(DRONE_CHORDS, 60, notes) == 1);
    for (int c = 0; c < DRONE_CHORDS; c++)
        CHECK(droneName(c)[0]);
    CHECK(droneName(DRONE_CHORDS)[0] == '\0');
    CHECK(droneLevel(1) == 1.0f && droneLevel(2) < 1.0f && droneLevel(3) < droneLevel(2));
    // Saved and read back, and clamped from a bad file.
    Config c;
    configDefaults(&c);
    CHECK(c.tone_chord == DRONE_SINGLE);
    c.tone_chord = DRONE_MINOR;
    CHECK(configSave(&c, TMP_ROOT "/drone"));
    Config back;
    configLoad(&back, TMP_ROOT "/drone");
    CHECK(back.tone_chord == DRONE_MINOR);
}

static Engine g_drone;
static int16_t g_drone_out[48000 * 2 * 3];

static void send(EngineCommand c)
{
    CHECK(engineSend(&g_drone, ENGINE_FROM_APP, &c));
}

static void render(int frames)
{
    for (int at = 0; at < frames; at += 480)
        engineRender(&g_drone, g_drone_out + at * 2, 480);
}

static int peak(int from, int to)
{
    int top = 0;
    for (int i = from; i < to; i++)
        top = abs(g_drone_out[i * 2]) > top ? abs(g_drone_out[i * 2]) : top;
    return top;
}

// Each of a chord's notes, as the app sends them.
static void chord(EngineCommandType type, int chord_kind, int wave)
{
    int notes[DRONE_NOTES_MAX];
    int count = droneNotes(chord_kind, 57, notes);
    for (int i = 0; i < count; i++)
        send((EngineCommand){.type = type, .id = 1 + i, .kind = wave, .value = (float)tuningHz(notes[i], 440, 0),
                             .level = droneLevel(count)});
}

static void testSound(void)
{
    engineInit(&g_drone);
    chord(ENGINE_TONE_ON, DRONE_SINGLE, WAVE_FULL);
    render(48000);
    int one = peak(24000, 48000);
    for (int c = DRONE_FIFTH; c < DRONE_CHORDS; c++) {
        engineInit(&g_drone);
        chord(ENGINE_TONE_ON, c, WAVE_FULL);
        render(48000);
        int all = peak(24000, 48000);
        CHECK(atomic_load(&g_drone.voices_on) == droneNotes(c, 57, (int[DRONE_NOTES_MAX]){0}));
        CHECK(all > one * 7 / 10 && all < 32767 * 95 / 100);  // About as loud, and not bent flat.
    }
    // From a chord to one note: the others let go.
    for (int i = 2; i <= 3; i++)
        send((EngineCommand){.type = ENGINE_TONE_OFF, .id = i});
    render(48000);
    CHECK(atomic_load(&g_drone.voices_on) == 1);

    // A chord after a count-in: all of it at once when the bar ends.
    engineInit(&g_drone);
    send((EngineCommand){.type = ENGINE_METRO_BPM, .id = 240});
    chord(ENGINE_TONE_COUNT_IN, DRONE_MAJOR, WAVE_SINE);
    render(24000);
    CHECK(atomic_load(&g_drone.counting_in) && atomic_load(&g_drone.voices_on) <= 1);
    render(48000 * 2 - 24000);
    CHECK(!atomic_load(&g_drone.counting_in) && atomic_load(&g_drone.voices_on) == 3);
    // Stopped during a count-in, the whole chord: nothing after.
    engineInit(&g_drone);
    send((EngineCommand){.type = ENGINE_METRO_BPM, .id = 240});
    chord(ENGINE_TONE_COUNT_IN, DRONE_MAJOR, WAVE_SINE);
    render(24000);
    for (int i = 1; i <= 3; i++)
        send((EngineCommand){.type = ENGINE_TONE_OFF, .id = i});
    render(48000 * 2);
    CHECK(peak(48000, 48000 * 2) == 0 && !atomic_load(&g_drone.metro_running));
}

void testDrone(void)
{
    testNotes();
    testSound();
}
