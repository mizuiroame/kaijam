// The preview's drone in Tones: the note alone, with its fifth, or a major or
// minor chord, by button and by touch, heard as that many notes.
#include <stdatomic.h>
#include <string.h>

#include "buttons.h"
#include "drone.h"
#include "preview.h"

static int tonesHeard(void)
{
    frames(30);
    return atomic_load(&g_engine.voices_on);
}

void previewDrone(void)
{
    appSetView(&g_app, VIEW_TONES, g_now);
    g_app.config.tone_note = 57;
    g_app.config.tone_chord = DRONE_SINGLE;
    g_app.tones_focus = TONES_SOUND;
    press(HidNpadButton_Down);
    expect(g_app.tones_focus == TONES_CHORD, "down from Sound: Drone");
    press(HidNpadButton_A);
    expect(g_app.tone_on && tonesHeard() == 1, "A plays the note alone");
    press(HidNpadButton_Right);
    expect(g_app.config.tone_chord == DRONE_FIFTH && tonesHeard() == 2, "right: root and fifth, heard");
    press(HidNpadButton_Right);
    expect(g_app.config.tone_chord == DRONE_MAJOR && tonesHeard() == 3, "a major chord");
    render("tones_drone_major");
    g_app.tones_focus = TONES_NOTE;
    arrows("the Drone control", HIT_CHORD);
    expect(g_app.tones_focus == TONES_CHORD, "a tap puts the ring on Drone");
    g_app.config.tone_chord = DRONE_MAJOR;
    appToneSync(&g_app);
    expect(tap(HIT_CHORD, 1) && g_app.config.tone_chord == DRONE_MINOR, "its right arrow: minor");
    render("tones_drone_minor");
    expect(tap(HIT_CHORD, 1) && g_app.config.tone_chord == DRONE_SINGLE, "and round to the note alone");
    frames(60);  // The others fade out.
    expect(tonesHeard() == 1, "the chord's other notes let go");
    press(HidNpadButton_Left);
    expect(g_app.config.tone_chord == DRONE_MINOR, "left goes round the other way");
    press(HidNpadButton_A);
    frames(60);
    expect(!g_app.tone_on && tonesHeard() == 0, "A stops all of it");
    g_app.config.tone_chord = DRONE_SINGLE;
    g_app.tones_focus = TONES_NOTE;
    appSetView(&g_app, VIEW_METRONOME, g_now);
}
