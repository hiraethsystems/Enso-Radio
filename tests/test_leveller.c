/* Even volume (core/leveller.c). */
#include <math.h>
#include <string.h>

#include "leveller.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include "test.h"

#define RATE 44100
#define BLOCK 1024

/* Feeds `seconds` of a 440 Hz sine of amplitude amp; returns the RMS in dB
 * of the last second out, and the largest sample out in *maxout. */
static double run(leveller *lv, double amp, double seconds, int *maxout)
{
    static int16_t buf[BLOCK * 2];
    long blocks = (long)(seconds * RATE / BLOCK), b, t = 0;
    double sum = 0;
    long counted = 0;
    *maxout = 0;
    for (b = 0; b < blocks; b++) {
        int i;
        for (i = 0; i < BLOCK; i++, t++) {
            int16_t v = (int16_t)lrint(amp * 32767.0 * sin(2 * M_PI * 440.0 * (double)t / RATE));
            buf[2 * i] = buf[2 * i + 1] = v;
        }
        leveller_process(lv, buf, BLOCK, RATE);
        for (i = 0; i < BLOCK * 2; i++) {
            int a = buf[i] < 0 ? -buf[i] : buf[i];
            if (a > *maxout)
                *maxout = a;
            if (b >= blocks - RATE / BLOCK) {
                double v = buf[i] / 32768.0;
                sum += v * v;
                counted++;
            }
        }
    }
    return 10.0 * log10(sum / (double)(counted ? counted : 1) + 1e-12);
}

void run_leveller_tests(void)
{
    leveller lv;
    int peak;
    double db;

    /* A quiet station (sine RMS -29 dB) comes up near the target. */
    leveller_reset(&lv);
    db = run(&lv, 0.05, 30, &peak);
    CHECK(fabs(db - LEVELLER_TARGET_DB) < 1.5);

    /* A loud one (RMS -6 dB) comes down to it. */
    leveller_reset(&lv);
    db = run(&lv, 0.7, 30, &peak);
    CHECK(fabs(db - LEVELLER_TARGET_DB) < 1.5);
    CHECK(peak <= 32000);

    /* Very quiet: limited to +12 dB. */
    leveller_reset(&lv);
    run(&lv, 0.005, 40, &peak);
    CHECK(fabs(leveller_gain_db(&lv) - LEVELLER_RANGE_DB) < 0.5);

    /* Silence isn't boosted: the gain stays where it was. */
    leveller_reset(&lv);
    run(&lv, 0.0, 10, &peak);
    CHECK(peak == 0);
    CHECK(fabs(leveller_gain_db(&lv)) < 0.01);

    /* A full-scale sine never clips. */
    leveller_reset(&lv);
    run(&lv, 1.0, 5, &peak);
    CHECK(peak <= 32000);
}
