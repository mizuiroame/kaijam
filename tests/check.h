// A minimal check macro shared by the host test files.
#pragma once

#include <stdio.h>

extern int g_failures;
extern int g_checks;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        g_checks++;                                                                  \
        if (!(cond)) {                                                               \
            g_failures++;                                                            \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                            \
    } while (0)

#define TMP_ROOT "/tmp/kaijam_test"

void testMidi(void);
void testGm(void);
void testDrums(void);
void testMetronome(void);
void testPractice(void);
void testSetups(void);
void testDrone(void);
void testPoly(void);
void testTapTempo(void);
void testSpsc(void);
void testEngine(void);
void testBeatLight(void);
void testLiveTap(void);
void testKeys(void);
void testTuning(void);
void testPitch(void);
void testPluck(void);
void testTuner(void);
void testMicRing(void);
void testConfig(void);
void testSettings(void);
void testAppRoot(void);
void testLang(void);
void testNotice(void);
void testTouch(void);
void testUpdate(void);
void testUpdateRelease(void);
