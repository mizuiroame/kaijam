// SPDX-License-Identifier: MIT
#include "gm_sounds.h"

#include "gm.h"
#include "lang.h"

typedef enum {
    P_PIANO,
    P_EPIANO,
    P_HARPSICHORD,
    P_MALLET,
    P_VIBES,
    P_ORGAN,
    P_PLUCKED,
    P_BASS,
    P_STRINGS,
    P_BRASS,
    P_REED,
    P_PIPE,
    P_LEAD,
    P_PAD,
    P_COUNT,
} PatchId;

//  ratio index end  time  fb   attack decay sustain release second ratio2 vibrato level pitch_decay
static const GmPatch PATCHES[P_COUNT] = {
    [P_PIANO] = {1.0f, 1.6f, 0.15f, 0.35f, 0.0f, 0.002f, 1.4f, 0.0f, 0.25f, 0.35f, 2.002f, 0.0f, 0.95f, true},
    [P_EPIANO] = {1.0f, 2.2f, 0.25f, 0.12f, 0.0f, 0.002f, 1.6f, 0.0f, 0.3f, 0.5f, 1.003f, 0.0f, 0.9f, true},
    [P_HARPSICHORD] = {3.0f, 2.2f, 0.9f, 0.25f, 0.3f, 0.001f, 0.9f, 0.0f, 0.12f, 0.0f, 1.0f, 0.0f, 0.8f, true},
    [P_MALLET] = {3.5f, 1.4f, 0.0f, 0.2f, 0.0f, 0.001f, 0.8f, 0.0f, 0.4f, 0.0f, 1.0f, 0.0f, 0.9f, true},
    [P_VIBES] = {1.0f, 0.7f, 0.05f, 0.3f, 0.0f, 0.002f, 2.2f, 0.0f, 0.6f, 0.4f, 4.0f, 0.006f, 0.9f, true},
    [P_ORGAN] = {2.0f, 0.6f, 0.6f, 1.0f, 0.1f, 0.008f, 0.3f, 1.0f, 0.06f, 0.45f, 2.0f, 0.0f, 0.55f, false},
    [P_PLUCKED] = {1.0f, 2.4f, 0.2f, 0.08f, 0.2f, 0.001f, 0.9f, 0.0f, 0.12f, 0.0f, 1.0f, 0.0f, 0.9f, true},
    [P_BASS] = {1.0f, 1.8f, 0.4f, 0.1f, 0.1f, 0.002f, 1.5f, 0.15f, 0.08f, 0.0f, 1.0f, 0.0f, 1.0f, false},
    [P_STRINGS] = {1.0f, 0.9f, 0.9f, 1.0f, 0.6f, 0.12f, 0.3f, 0.9f, 0.35f, 0.7f, 1.004f, 0.004f, 0.5f, false},
    [P_BRASS] = {1.0f, 2.0f, 1.2f, 0.1f, 0.5f, 0.03f, 0.3f, 0.8f, 0.1f, 0.0f, 1.0f, 0.003f, 0.6f, false},
    [P_REED] = {2.0f, 1.0f, 0.8f, 0.2f, 0.2f, 0.03f, 0.3f, 0.9f, 0.08f, 0.0f, 1.0f, 0.004f, 0.6f, false},
    [P_PIPE] = {1.0f, 0.3f, 0.2f, 0.3f, 0.0f, 0.05f, 0.4f, 0.9f, 0.1f, 0.0f, 1.0f, 0.005f, 0.7f, false},
    [P_LEAD] = {1.0f, 1.2f, 1.0f, 0.2f, 0.9f, 0.005f, 0.3f, 0.9f, 0.1f, 0.4f, 1.005f, 0.003f, 0.45f, false},
    [P_PAD] = {1.0f, 0.8f, 0.6f, 1.0f, 0.5f, 0.4f, 0.5f, 0.9f, 0.8f, 0.8f, 1.006f, 0.0f, 0.45f, false},
};

// Each group of eight programs, then the programs with a sound of their own.
static const PatchId GROUPS[16] = {P_PIANO, P_MALLET, P_ORGAN, P_PLUCKED, P_BASS, P_STRINGS, P_STRINGS, P_BRASS,
                                   P_REED, P_PIPE, P_LEAD, P_PAD, P_PAD, P_PLUCKED, P_MALLET, P_PIPE};

const GmPatch *gmPatch(int program)
{
    program &= 0x7F;
    switch (program) {
    case 4:
    case 5: return &PATCHES[P_EPIANO];
    case 6:
    case 7: return &PATCHES[P_HARPSICHORD];
    case 11: return &PATCHES[P_VIBES];
    case 45:
    case 46: return &PATCHES[P_PLUCKED];  // Pizzicato, harp.
    case 47: return &PATCHES[P_BASS];     // Timpani.
    case 109:
    case 110:
    case 111: return &PATCHES[P_REED];    // Bagpipe, fiddle, shanai.
    default: return &PATCHES[GROUPS[program / 8]];
    }
}

#define DRUM_FIRST 35
#define DRUM_LAST 81

//   hz     sweep sweep_s tone tone_s noise noise_s lowpass highpass metal bursts
static const GmDrum KICK = {55, 2.5f, 0.03f, 1.0f, 0.25f, 0.15f, 0.01f, 3000, 0, 0, 0};
static const GmDrum SNARE = {190, 0.3f, 0.02f, 0.5f, 0.08f, 0.8f, 0.12f, 9000, 1500, 0, 0};
static const GmDrum RIM = {1700, 0, 0.01f, 0.5f, 0.01f, 0.5f, 0.008f, 0, 2000, 0, 0};
static const GmDrum CLAP = {0, 0, 0.01f, 0, 0.01f, 0.9f, 0.09f, 5000, 900, 0, 3};
static const GmDrum HAT_CLOSED = {0, 0, 0.01f, 0, 0.01f, 0.7f, 0.04f, 0, 7000, 0, 0};
static const GmDrum HAT_PEDAL = {0, 0, 0.01f, 0, 0.01f, 0.5f, 0.05f, 0, 6000, 0, 0};
static const GmDrum HAT_OPEN = {0, 0, 0.01f, 0, 0.01f, 0.7f, 0.35f, 0, 7000, 0, 0};
static const GmDrum CRASH = {3000, 0, 0.01f, 0.25f, 0.6f, 0.8f, 1.2f, 0, 4000, 2.5f, 0};
static const GmDrum RIDE = {3200, 0, 0.01f, 0.3f, 0.8f, 0.4f, 0.9f, 0, 5000, 2.0f, 0};
static const GmDrum RIDE_BELL = {2500, 0, 0.01f, 0.5f, 0.6f, 0.1f, 0.3f, 0, 5000, 1.5f, 0};
static const GmDrum TAMBOURINE = {5000, 0, 0.01f, 0.2f, 0.1f, 0.6f, 0.15f, 0, 6000, 2.0f, 0};
static const GmDrum COWBELL = {560, 0, 0.01f, 0.6f, 0.25f, 0, 0.01f, 0, 0, 1.2f, 0};
static const GmDrum SHAKER = {0, 0, 0.01f, 0, 0.01f, 0.5f, 0.06f, 0, 5000, 0, 0};
static const GmDrum WOOD = {1100, 0.1f, 0.01f, 0.7f, 0.04f, 0.1f, 0.01f, 0, 2000, 0, 0};
static const GmDrum TRIANGLE = {4000, 0, 0.01f, 0.4f, 0.9f, 0, 0.01f, 0, 0, 0.8f, 0};
static const GmDrum TICK = {2000, 0, 0.01f, 0.4f, 0.02f, 0.2f, 0.01f, 0, 3000, 0, 0};

// Electronic: a long, low kick, and brighter, more metallic cymbals.
static const GmDrum E_KICK = {50, 3.0f, 0.05f, 1.0f, 0.6f, 0.05f, 0.005f, 2000, 0, 0, 0};
static const GmDrum E_SNARE = {220, 0.2f, 0.02f, 0.45f, 0.1f, 0.7f, 0.15f, 8000, 1000, 0, 0};
static const GmDrum E_HAT_CLOSED = {6000, 0, 0.01f, 0.25f, 0.03f, 0.5f, 0.04f, 0, 8000, 3.0f, 0};
static const GmDrum E_HAT_OPEN = {6000, 0, 0.01f, 0.25f, 0.3f, 0.5f, 0.3f, 0, 8000, 3.0f, 0};

static GmDrum tom(float hz, float ring)
{
    return (GmDrum){hz, 0.5f, 0.05f, 0.9f, ring, 0.2f, 0.05f, 4000, 0, 0, 0};
}

static GmDrum conga(float hz)
{
    return (GmDrum){hz, 0.2f, 0.02f, 0.8f, 0.18f, 0.1f, 0.01f, 3000, 0, 0, 0};
}

static void kit(GmDrum out[DRUM_LAST - DRUM_FIRST + 1], bool electronic)
{
    for (int n = DRUM_FIRST; n <= DRUM_LAST; n++)
        out[n - DRUM_FIRST] = TICK;
#define SET(note, drum) out[(note) - DRUM_FIRST] = (drum)
    SET(35, electronic ? E_KICK : KICK);
    SET(36, electronic ? E_KICK : KICK);
    SET(37, RIM);
    SET(38, electronic ? E_SNARE : SNARE);
    SET(40, electronic ? E_SNARE : SNARE);
    SET(39, CLAP);
    SET(42, electronic ? E_HAT_CLOSED : HAT_CLOSED);
    SET(44, HAT_PEDAL);
    SET(46, electronic ? E_HAT_OPEN : HAT_OPEN);
    static const int TOMS[6] = {41, 43, 45, 47, 48, 50};
    for (int i = 0; i < 6; i++)
        SET(TOMS[i], tom(80.0f + 22.0f * i, electronic ? 0.5f : 0.3f));
    SET(49, CRASH);
    SET(52, CRASH);
    SET(55, CRASH);
    SET(57, CRASH);
    SET(51, RIDE);
    SET(59, RIDE);
    SET(53, RIDE_BELL);
    SET(54, TAMBOURINE);
    SET(56, COWBELL);
    static const float CONGAS[7] = {400, 300, 350, 250, 200, 300, 250};  // Bongos, congas, timbales.
    for (int i = 0; i < 7; i++)
        SET(60 + i, conga(CONGAS[i]));
    SET(67, ((GmDrum){900, 0, 0.01f, 0.5f, 0.2f, 0, 0.01f, 0, 0, 1.0f, 0}));
    SET(68, ((GmDrum){700, 0, 0.01f, 0.5f, 0.2f, 0, 0.01f, 0, 0, 1.0f, 0}));
    SET(69, SHAKER);
    SET(70, SHAKER);
    SET(75, ((GmDrum){2500, 0, 0.01f, 0.7f, 0.03f, 0, 0.01f, 0, 0, 0, 0}));
    SET(76, WOOD);
    SET(77, ((GmDrum){800, 0.1f, 0.01f, 0.7f, 0.04f, 0.1f, 0.01f, 0, 2000, 0, 0}));
    SET(80, TRIANGLE);
    SET(81, ((GmDrum){4000, 0, 0.01f, 0.4f, 0.15f, 0, 0.01f, 0, 0, 0.8f, 0}));
#undef SET
}

static GmDrum g_kits[2][DRUM_LAST - DRUM_FIRST + 1];

void gmSoundsInit(void)
{
    kit(g_kits[0], false);
    kit(g_kits[1], true);
}

const GmDrum *gmDrum(bool electronic, int note)
{
    note = note < DRUM_FIRST ? DRUM_FIRST : note > DRUM_LAST ? DRUM_LAST : note;
    return &g_kits[electronic][note - DRUM_FIRST];
}

int gmSoundProgram(int sound)
{
    static const int PROGRAMS[GM_SOUND_COUNT] = {0, 4, 16, 48, 11, 81};
    return sound >= 0 && sound < GM_SOUND_COUNT ? PROGRAMS[sound] : 0;
}

const char *gmSoundName(int sound)
{
    static const char *const NAMES[GM_SOUND_COUNT] = {N_("Piano"), N_("Electric piano"), N_("Organ"),
                                                       N_("Strings"), N_("Vibraphone"), N_("Synth")};
    return sound >= 0 && sound < GM_SOUND_COUNT ? NAMES[sound] : NAMES[0];
}

const char *gmProgramGroup(int program)
{
    static const char *const GROUP_NAMES[16] = {
        N_("Piano"), N_("Bells"), N_("Organ"), N_("Guitar"), N_("Bass"), N_("Strings"), N_("Ensemble"), N_("Brass"),
        N_("Reed"), N_("Pipe"), N_("Synth lead"), N_("Synth pad"), N_("Synth effects"), N_("Ethnic"),
        N_("Percussion"), N_("Sound effects")};
    return GROUP_NAMES[(program & 0x7F) / 8];
}
