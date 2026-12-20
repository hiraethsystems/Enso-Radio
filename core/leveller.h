/*
 * Even volume: a slow automatic gain that brings quiet and loud stations
 * towards the same loudness. It measures the average level over a few
 * seconds (silence doesn't count, so it isn't boosted), moves the gain
 * slowly towards LEVELLER_TARGET_DB, within +-LEVELLER_RANGE_DB, and never
 * lets a peak clip. Interleaved stereo 16-bit PCM, processed in place.
 */
#ifndef ENSO_LEVELLER_H
#define ENSO_LEVELLER_H

#include <stddef.h>
#include <stdint.h>

#define LEVELLER_TARGET_DB (-18.0) /* RMS, dB below full scale */
#define LEVELLER_RANGE_DB 12.0

typedef struct {
    double level; /* smoothed mean square (full scale 1.0) */
    double gain;  /* applied at the end of the last block */
    int primed;   /* level has been measured */
} leveller;

/* A new station: starts at unity gain, measuring afresh. */
void leveller_reset(leveller *lv);

/* Levels `frames` stereo frames at `rate` Hz in place. */
void leveller_process(leveller *lv, int16_t *pcm, size_t frames, long rate);

/* The gain in dB applied at the end of the last block. */
double leveller_gain_db(const leveller *lv);

#endif
