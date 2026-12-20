#include "leveller.h"

#include <math.h>

#define LEVEL_TAU_S 3.0    /* how long the level measure looks back */
#define UP_TAU_S 6.0       /* the gain rises slowly... */
#define DOWN_TAU_S 1.5     /* ...and falls faster */
#define SILENCE_DB (-50.0) /* quieter blocks don't change the measure */
#define PEAK_MAX 32000.0   /* a peak is never boosted past this */

static double db_to_ms(double db)
{
    double a = pow(10.0, db / 20.0);
    return a * a;
}

void leveller_reset(leveller *lv)
{
    lv->level = db_to_ms(LEVELLER_TARGET_DB);
    lv->gain = 1.0;
    lv->primed = 0;
}

double leveller_gain_db(const leveller *lv)
{
    return 20.0 * log10(lv->gain > 1e-9 ? lv->gain : 1e-9);
}

void leveller_process(leveller *lv, int16_t *pcm, size_t frames, long rate)
{
    double sum = 0, peak = 0, ms, dur, want, from, to, step, g;
    double lo = pow(10.0, -LEVELLER_RANGE_DB / 20.0), hi = pow(10.0, LEVELLER_RANGE_DB / 20.0);
    size_t i, n = frames * 2;
    if (!frames || rate <= 0)
        return;
    for (i = 0; i < n; i++) {
        double v = pcm[i];
        sum += v * v;
        if (fabs(v) > peak)
            peak = fabs(v);
    }
    ms = sum / (double)n / (32768.0 * 32768.0);
    dur = (double)frames / (double)rate;
    if (ms > db_to_ms(SILENCE_DB)) {
        if (!lv->primed) {
            /* The first sound sets the measure straight away. */
            lv->level = ms;
            lv->primed = 1;
        } else
            lv->level += (ms - lv->level) * (1.0 - exp(-dur / LEVEL_TAU_S));
    }
    want = lv->primed ? sqrt(db_to_ms(LEVELLER_TARGET_DB) / lv->level) : 1.0;
    if (want < lo)
        want = lo;
    if (want > hi)
        want = hi;
    from = lv->gain;
    to = from + (want - from) * (1.0 - exp(-dur / (want < from ? DOWN_TAU_S : UP_TAU_S)));
    /* No peak in this block goes past PEAK_MAX. */
    if (peak > 0 && to * peak > PEAK_MAX)
        to = PEAK_MAX / peak;
    if (peak > 0 && from * peak > PEAK_MAX)
        from = PEAK_MAX / peak;
    step = (to - from) / (double)frames;
    g = from;
    for (i = 0; i < frames; i++, g += step) {
        long l = lrint(pcm[2 * i] * g), r = lrint(pcm[2 * i + 1] * g);
        pcm[2 * i] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        pcm[2 * i + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
    lv->gain = to;
}
