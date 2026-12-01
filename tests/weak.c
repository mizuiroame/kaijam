// How faint and how suppressed a plucked string can be and still be read: a
// table over levels and microphones, to compare one tuner with another.
// Wrong: any steady reading over 15 cents from the string.
#include "test_tuner.c"

int g_failures, g_checks;

static const int INSTRUMENTS[] = {INSTRUMENT_GUITAR, INSTRUMENT_BASS, INSTRUMENT_UKULELE, INSTRUMENT_VIOLIN};

static void row(const char *name, const MicModel *mic, double level, bool chosen)
{
    int strings = 0, read = 0, wrong = 0, hops = 0;
    double db = 0;
    for (int n = 0; n < 4; n++) {
        Tuning t = instrumentTuning(INSTRUMENTS[n], NULL);
        for (int s = 0; s < t.count; s++, strings++) {
            double note = tuningHz(t.notes[s], 440, 0), hz = note * pow(2, (s * 17 % 60 - 30) / 1200.0);
            pluckInto(hz, level, 6);
            signalThroughMic(g_sound, SOUND_S * SIGNAL_RATE, mic);
            db += pluckLevel(g_sound + SIGNAL_RATE / 2, SIGNAL_RATE / 4);
            Heard h = listen(g_sound, SOUND_S * SIGNAL_RATE, chosen ? note : 0, hz, 0.5);
            read += h.steady > 0;
            wrong += h.wrong > 0;
            hops += h.steady;
        }
    }
    printf("%-22s level %-6g (%4.0f dB) %-6s read %2d of %d, wrong %d, shown %3.0f ms each\n", name, level, db / strings,
           chosen ? "chosen" : "any", read, strings, wrong, strings ? hops * 1000.0 * PLUCK_HOP / PITCH_RATE / strings : 0);
}

int main(void)
{
    static const double LEVELS[] = {0.1, 0.03, 0.015, 0.008, 0.004, 0.002};
    static const struct {
        const char *name;
        MicModel mic;
    } MICS[] = {{"held 0.6 s, cut 100", {.cut_hz = 100, .hold_s = 0.6, .noise_db = -75}}, {"held 0.25 s, cut 200", {.cut_hz = 200, .hold_s = 0.25, .noise_db = -75}},
                {"held 0.1 s, cut 250", {.cut_hz = 250, .hold_s = 0.1, .noise_db = -75}}};
    for (int m = 0; m < 3; m++)
        for (int i = 0; i < 6; i++)
            for (int chosen = 0; chosen < 2; chosen++)
                row(MICS[m].name, &MICS[m].mic, LEVELS[i], chosen);
    return 0;
}
