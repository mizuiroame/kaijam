// Runs every host test file.
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"

int g_failures;
int g_checks;

int main(int argc, char **argv)
{
    bool tuner_only = argc > 1 && strcmp(argv[1], "tuner") == 0;
    if (system("rm -rf " TMP_ROOT " && mkdir -p " TMP_ROOT) != 0)
        return 1;
    if (!tuner_only) {
        testMidi();
        testGm();
        testDrums();
        testSpsc();
        testMetronome();
        testPractice();
        testSetups();
        testDrone();
        testPoly();
        testTapTempo();
        testEngine();
        testBeatLight();
        testLiveTap();
    testKeys();
        testTuning();
        testMicRing();
        testConfig();
        testSettings();
        testTouch();
        testAppRoot();
        testLang();
        testNotice();
        testUpdate();
        testUpdateRelease();
    }
    testPitch();
    testPluck();
    testTuner();
    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures != 0;
}
