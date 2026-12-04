// SPDX-License-Identifier: MIT
#include "gm_sounds.h"

#include <math.h>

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

// Acoustic: struck skins and cast cymbals. Longer, noisier bodies, snare wires,
// a beater's thump, and cymbals of dense, inharmonic partials with a wash of noise.
static const GmDrum A_KICK = {.hz = 58, .sweep = 1.2f, .sweep_s = 0.03f, .body = 1.0f, .body_s = 0.4f,
                              .body2 = 0.25f, .body2_ratio = 1.58f, .noise = 0.35f, .noise_s = 0.08f,
                              .noise_hz = 900, .noise_q = 0.7f, .noise_mode = GM_NOISE_LOW, .click = 0.35f,
                              .level = 1.0f};
static const GmDrum A_SNARE = {.hz = 185, .sweep = 0.25f, .sweep_s = 0.02f, .body = 0.55f, .body_s = 0.3f,
                               .body2 = 0.35f, .body2_ratio = 1.62f, .noise = 0.9f, .noise_s = 0.4f,
                               .noise_hz = 4200, .noise_q = 0.6f, .noise_mode = GM_NOISE_BAND, .click = 0.4f,
                               .level = 0.7f};
static const GmDrum A_RIM = {.hz = 950, .body = 0.6f, .body_s = 0.05f, .body2 = 0.4f, .body2_ratio = 2.3f,
                             .noise = 0.5f, .noise_s = 0.04f, .noise_hz = 3500, .noise_q = 1.5f,
                             .noise_mode = GM_NOISE_BAND, .click = 0.5f, .level = 0.8f};
static const GmDrum A_CLAP = {.noise = 1.0f, .noise_s = 0.15f, .noise_hz = 1600, .noise_q = 0.9f,
                              .noise_mode = GM_NOISE_BAND, .bursts = 2, .burst_gap_s = 0.013f, .level = 1.4f};
static const GmDrum A_HAT = {.metal = 0.7f, .metal_s = 0.1f, .metal_hz = 520, .metal_set = GM_METAL_CYMBAL,
                             .metal_band_hz = 9000, .metal_q = 0.8f, .metal_high_hz = 6500, .noise = 0.5f,
                             .noise_s = 0.09f, .noise_hz = 8000, .noise_q = 0.7f, .noise_mode = GM_NOISE_HIGH,
                             .attack_s = 0.0005f, .level = 0.9f};
static const GmDrum A_CRASH = {.metal = 0.55f, .metal_s = 2.4f, .metal_hz = 380, .metal_set = GM_METAL_CYMBAL,
                               .metal_band_hz = 5500, .metal_q = 0.5f, .metal_high_hz = 2500, .noise = 0.75f,
                               .noise_s = 2.0f, .noise_hz = 7000, .noise_q = 0.5f, .noise_mode = GM_NOISE_BAND,
                               .click = 0.3f, .attack_s = 0.001f, .level = 1.0f};
static const GmDrum A_RIDE = {.metal = 0.7f, .metal_s = 2.8f, .metal_hz = 420, .metal_set = GM_METAL_BELL,
                              .metal_band_hz = 4500, .metal_q = 1.0f, .metal_high_hz = 2000, .noise = 0.3f,
                              .noise_s = 1.6f, .noise_hz = 6500, .noise_q = 0.7f, .noise_mode = GM_NOISE_HIGH,
                              .click = 0.35f, .level = 1.1f};
static const GmDrum A_BELL = {.metal = 1.0f, .metal_s = 1.6f, .metal_hz = 700, .metal_set = GM_METAL_BELL,
                              .metal_band_hz = 3500, .metal_q = 1.5f, .metal_high_hz = 1500, .click = 0.2f,
                              .level = 0.7f};
static const GmDrum A_TAMBOURINE = {.metal = 0.6f, .metal_s = 0.3f, .metal_hz = 1300, .metal_set = GM_METAL_CYMBAL,
                                    .metal_band_hz = 8500, .metal_q = 1.5f, .metal_high_hz = 6000, .noise = 0.6f,
                                    .noise_s = 0.25f, .noise_hz = 7000, .noise_q = 0.7f,
                                    .noise_mode = GM_NOISE_HIGH, .attack_s = 0.002f, .level = 0.85f};
static const GmDrum A_COWBELL = {.metal = 1.0f, .metal_s = 0.22f, .metal_hz = 470, .metal_set = GM_METAL_COWBELL,
                                 .metal_band_hz = 1900, .metal_q = 0.8f, .metal_high_hz = 300, .noise = 0.25f,
                                 .noise_s = 0.05f, .noise_hz = 3500, .noise_q = 1.0f, .noise_mode = GM_NOISE_BAND,
                                 .click = 0.4f, .level = 0.85f};
static const GmDrum A_MARACAS = {.noise = 0.8f, .noise_s = 0.1f, .noise_hz = 6500, .noise_q = 1.0f,
                                 .noise_mode = GM_NOISE_BAND, .attack_s = 0.008f, .level = 1.2f};

// Electronic: a drum machine's (TR-808 and TR-909 style). A sine-sweep kick,
// two tones and bright noise for the snare, the 808's six squares for the
// hats and cymbals, a clap of repeated bursts, and pure-sine toms and congas.
static const GmDrum E_KICK = {.hz = 48, .sweep = 4.0f, .sweep_s = 0.05f, .body = 1.0f, .body_s = 0.9f,
                              .click = 0.6f, .level = 1.0f};
static const GmDrum E_SNARE = {.hz = 180, .sweep = 0.4f, .sweep_s = 0.015f, .body = 0.6f, .body_s = 0.14f,
                               .body2 = 0.4f, .body2_ratio = 1.83f, .noise = 0.8f, .noise_s = 0.25f,
                               .noise_hz = 1800, .noise_q = 0.7f, .noise_mode = GM_NOISE_HIGH, .level = 0.65f};
static const GmDrum E_RIM = {.hz = 1700, .body = 0.5f, .body_s = 0.035f, .body2 = 0.5f, .body2_ratio = 0.27f,
                             .noise = 0.15f, .noise_s = 0.02f, .noise_hz = 3000, .noise_q = 0.7f,
                             .noise_mode = GM_NOISE_HIGH, .level = 0.8f};
static const GmDrum E_CLAP = {.noise = 1.0f, .noise_s = 0.4f, .noise_hz = 1100, .noise_q = 1.8f,
                              .noise_mode = GM_NOISE_BAND, .bursts = 4, .burst_gap_s = 0.01f, .level = 2.3f};
static const GmDrum E_HAT = {.metal = 1.0f, .metal_s = 0.07f, .metal_hz = 205, .metal_set = GM_METAL_808,
                             .metal_band_hz = 10000, .metal_q = 1.2f, .metal_high_hz = 7000, .noise = 0.1f,
                             .noise_s = 0.05f, .noise_hz = 9000, .noise_q = 0.7f, .noise_mode = GM_NOISE_HIGH,
                             .level = 3.5f};
static const GmDrum E_CRASH = {.metal = 1.0f, .metal_s = 1.5f, .metal_hz = 205, .metal_set = GM_METAL_808,
                               .metal_band_hz = 6000, .metal_q = 0.7f, .metal_high_hz = 3200, .noise = 0.25f,
                               .noise_s = 0.6f, .noise_hz = 7000, .noise_q = 0.7f, .noise_mode = GM_NOISE_HIGH,
                               .level = 2.2f};
static const GmDrum E_RIDE = {.metal = 1.0f, .metal_s = 1.2f, .metal_hz = 300, .metal_set = GM_METAL_808,
                              .metal_band_hz = 8000, .metal_q = 1.0f, .metal_high_hz = 4500, .noise = 0.1f,
                              .noise_s = 0.4f, .noise_hz = 9000, .noise_q = 0.7f, .noise_mode = GM_NOISE_HIGH,
                              .level = 2.8f};
static const GmDrum E_TAMBOURINE = {.noise = 0.9f, .noise_s = 0.09f, .noise_hz = 9000, .noise_q = 0.7f,
                                    .noise_mode = GM_NOISE_HIGH, .bursts = 3, .burst_gap_s = 0.03f, .level = 1.0f};
static const GmDrum E_COWBELL = {.metal = 1.0f, .metal_s = 0.5f, .metal_hz = 540, .metal_set = GM_METAL_COWBELL,
                                 .metal_band_hz = 2640, .metal_q = 2.0f, .metal_high_hz = 500, .level = 1.1f};
static const GmDrum E_MARACAS = {.noise = 0.8f, .noise_s = 0.05f, .noise_hz = 7000, .noise_q = 0.7f,
                                 .noise_mode = GM_NOISE_HIGH, .attack_s = 0.003f, .level = 0.8f};

static const GmDrum TICK = {.hz = 2000, .body = 0.4f, .body_s = 0.04f, .noise = 0.2f, .noise_s = 0.02f,
                            .noise_hz = 3000, .noise_q = 0.7f, .noise_mode = GM_NOISE_HIGH, .level = 1.0f};

static GmDrum tom(bool electronic, float hz)
{
    if (electronic)  // The 808's: a sine falling in pitch, no skin noise.
        return (GmDrum){.hz = hz * 0.9f, .sweep = 0.6f, .sweep_s = 0.12f, .body = 1.0f, .body_s = 0.9f,
                        .click = 0.1f, .level = 0.95f};
    return (GmDrum){.hz = hz, .sweep = 0.25f, .sweep_s = 0.08f, .body = 0.9f, .body_s = 0.7f, .body2 = 0.3f,
                    .body2_ratio = 1.5f, .noise = 0.35f, .noise_s = 0.08f, .noise_hz = 2500, .noise_q = 0.8f,
                    .noise_mode = GM_NOISE_BAND, .click = 0.4f, .level = 0.75f};
}

static GmDrum conga(bool electronic, float hz)
{
    if (electronic)
        return (GmDrum){.hz = hz, .sweep = 0.15f, .sweep_s = 0.02f, .body = 1.0f, .body_s = 0.35f, .click = 0.1f,
                        .level = 0.85f};
    return (GmDrum){.hz = hz, .sweep = 0.08f, .sweep_s = 0.02f, .body = 0.85f, .body_s = 0.4f, .body2 = 0.25f,
                    .body2_ratio = 1.5f, .noise = 0.3f, .noise_s = 0.04f, .noise_hz = 3000, .noise_q = 0.8f,
                    .noise_mode = GM_NOISE_BAND, .click = 0.4f, .level = 0.85f};
}

static GmDrum withRing(GmDrum d, float metal_s, float noise_s, float level)
{
    d.metal_s = metal_s;
    d.noise_s = noise_s;
    d.level *= level;
    return d;
}

static GmDrum knock(float hz, float ring, float ratio)
{
    return (GmDrum){.hz = hz, .body = 0.7f, .body_s = ring, .body2 = 0.3f, .body2_ratio = ratio, .click = 0.2f,
                    .level = 0.9f};
}

static void cymbals(GmDrum out[], bool electronic)
{
#define SET(note, drum) out[(note) - DRUM_FIRST] = (drum)
    GmDrum hat = electronic ? E_HAT : A_HAT, crash = electronic ? E_CRASH : A_CRASH;
    GmDrum ride = electronic ? E_RIDE : A_RIDE;
    SET(42, hat);
    SET(44, ((GmDrum){.metal = hat.metal, .metal_s = hat.metal_s * 1.3f, .metal_hz = hat.metal_hz,
                      .metal_set = hat.metal_set, .metal_band_hz = hat.metal_band_hz, .metal_q = hat.metal_q,
                      .metal_high_hz = hat.metal_high_hz, .noise = hat.noise * 0.6f, .noise_s = 0.06f,
                      .noise_hz = 5000, .noise_q = 1.0f, .noise_mode = GM_NOISE_BAND, .attack_s = 0.004f,
                      .level = hat.level * 1.5f}));  // The pedal's "chick": softer onset, lower.
    SET(46, withRing(hat, electronic ? 0.5f : 1.0f, electronic ? 0.3f : 0.9f, 0.9f));
    SET(49, crash);
    SET(57, crash);
    SET(52, withRing(crash, crash.metal_s * 0.7f, crash.noise_s * 0.5f, 0.9f));  // China.
    SET(55, withRing(crash, crash.metal_s * 0.4f, crash.noise_s * 0.4f, 0.8f));  // Splash.
    SET(51, ride);
    SET(59, ride);
    SET(53, A_BELL);
#undef SET
}

static void kit(GmDrum out[DRUM_LAST - DRUM_FIRST + 1], bool electronic)
{
    for (int n = DRUM_FIRST; n <= DRUM_LAST; n++)
        out[n - DRUM_FIRST] = TICK;
#define SET(note, drum) out[(note) - DRUM_FIRST] = (drum)
    SET(35, electronic ? E_KICK : A_KICK);
    SET(36, electronic ? E_KICK : A_KICK);
    SET(37, electronic ? E_RIM : A_RIM);
    SET(38, electronic ? E_SNARE : A_SNARE);
    SET(40, electronic ? E_SNARE : A_SNARE);
    SET(39, electronic ? E_CLAP : A_CLAP);
    static const int TOMS[6] = {41, 43, 45, 47, 48, 50};
    for (int i = 0; i < 6; i++)
        SET(TOMS[i], tom(electronic, 82.0f * powf(2.0f, (float)i * 0.25f)));
    cymbals(out, electronic);
    SET(54, electronic ? E_TAMBOURINE : A_TAMBOURINE);
    SET(56, electronic ? E_COWBELL : A_COWBELL);
    static const float CONGAS[7] = {400, 300, 350, 330, 240, 330, 260};  // Bongos, congas, timbales.
    for (int i = 0; i < 7; i++)
        SET(60 + i, conga(electronic, CONGAS[i]));
    GmDrum agogo = {.metal = 1.0f, .metal_s = 0.6f, .metal_hz = 900, .metal_set = GM_METAL_BELL,
                    .metal_band_hz = 2500, .metal_q = 1.0f, .metal_high_hz = 600, .level = 0.7f};
    SET(67, agogo);
    agogo.metal_hz = 700;
    SET(68, agogo);
    SET(69, electronic ? E_MARACAS : A_MARACAS);
    SET(70, electronic ? E_MARACAS : A_MARACAS);
    SET(75, knock(2500, 0.08f, 2.7f));  // Claves.
    SET(76, knock(1100, 0.06f, 1.9f));  // Wood blocks.
    SET(77, knock(800, 0.07f, 1.9f));
    SET(80, ((GmDrum){.hz = 4000, .body = 0.5f, .body_s = 0.2f, .body2 = 0.3f, .body2_ratio = 2.76f, .level = 0.8f}));
    SET(81, ((GmDrum){.hz = 4000, .body = 0.5f, .body_s = 1.5f, .body2 = 0.3f, .body2_ratio = 2.76f, .level = 0.8f}));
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
