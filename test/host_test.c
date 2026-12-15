/* PC test for the pitch code in firmware/main.c.
 * main.c is included as it is, only the hardware registers are stubbed. Fake
 * guitar-like blocks are put in the firmware's own sample buffer instead of
 * coming from the ADC.
 *
 * run it with:  make -C test run
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define main firmware_main
#include "../firmware/main.c"
#undef main

static uint32_t rng_state = 12345u;
static double rnd(void)                 /* uniform in [-1, 1), deterministic */
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return ((rng_state >> 8) / (double)(1u << 24)) * 2.0 - 1.0;
}

/* harmonic mixes (relative amplitude of harmonics 1..4) */
static const double mix[3][4] = {
    {1.0, 0.5, 0.3, 0.2},   /* normal pluck */
    {0.3, 1.0, 0.5, 0.3},   /* weak fundamental, strong second harmonic */
    {1.0, 0.2, 0.0, 0.0},   /* almost a pure tone */
};

/* fill buf[] with a block: peak = signal peak in ADC codes around mid-scale */
static void make_block(double f0, const double *h, double peak, int hum, double noise_codes)
{
    double norm = 0.0;
    for (int k = 0; k < 4; k++) norm += h[k];
    for (uint32_t i = 0; i < N_SAMP; i++) {
        double t = (double)i / FS_HZ, v = 0.0;
        for (int k = 0; k < 4; k++) v += h[k] * sin(2.0 * M_PI * f0 * (k + 1) * t + 0.3 * k);
        v = v / norm * peak;
        if (hum) v += 0.15 * peak * sin(2.0 * M_PI * 50.0 * t + 1.0);
        v += noise_codes * rnd();
        double c = 2048.0 + v;
        buf[i] = (uint16_t)(c < 0 ? 0 : c > 4095 ? 4095 : lround(c));
    }
}

static double cents(double f, double ref) { return 1200.0 * log2(f / ref); }

int main(void)
{
    int fails = 0;

    /* 1. log2_f against libm over the range the tuner uses */
    double worst_log = 0.0;
    for (double r = 0.9; r < 1.1; r += 0.0005) {
        double e = fabs(log2_f((float)r) - log2(r));
        if (e > worst_log) worst_log = e;
    }
    printf("log2_f   worst error vs libm: %.2e (octaves) = %.4f cents\n", worst_log, worst_log * 1200.0);
    if (worst_log * 1200.0 > 0.01) { puts("FAIL log2_f"); fails++; }

    /* 2. median of the last three */
    float a[3] = {82.4f, 85.3f, 82.5f};
    if (middle_value(a, 3) != 82.5f) { puts("FAIL middle_value"); fails++; }

    /* 3. all six strings, -40..+40 cents, three harmonic mixes, with and without hum */
    int blocks = 0, found = 0, octave_err = 0, dir_wrong = 0;
    double worst = 0.0;
    for (int s = 0; s < 6; s++)
    for (int off = -40; off <= 40; off += 10)
    for (int m = 0; m < 3; m++)
    for (int hum = 0; hum < 2; hum++) {
        double f0 = target[s] * pow(2.0, off / 1200.0);
        make_block(f0, mix[m], 900.0, hum, 8.0);
        blocks++;
        if (!loud_enough((uint32_t)s)) continue;
        float f;
        if (!find_pitch(&f)) continue;
        found++;
        double e = cents(f, f0);
        if (fabs(e) > 600.0) octave_err++;
        else if (fabs(e) > worst) worst = fabs(e);
        /* direction as the firmware would report it (same maths as show_result) */
        float c = 1200.0f * log2_f(f / target[s]);
        if (abs(off) >= 10 && ((off > 0) != (c > 0.0f))) dir_wrong++;
    }
    printf("blocks %d, pitch found %d, octave errors %d, worst error %.2f cents, wrong direction (>=10 cents off) %d\n",
           blocks, found, octave_err, worst, dir_wrong);
    if (found != blocks || octave_err || worst > 5.0 || dir_wrong) { puts("FAIL sweep"); fails++; }

    /* 4. sensitivity to a decaying signal (informational) */
    printf("\nsignal peak (codes)   worst error (cents)   found / blocks\n");
    double peaks[3] = {900.0, 350.0, 150.0};
    for (int p = 0; p < 3; p++) {
        double w = 0.0; int n = 0, ok = 0;
        for (int s = 0; s < 6; s++)
        for (int off = -40; off <= 40; off += 20)
        for (int m = 0; m < 3; m++) {
            double f0 = target[s] * pow(2.0, off / 1200.0);
            make_block(f0, mix[m], peaks[p], 1, 8.0);
            n++;
            float f;
            if (!find_pitch(&f)) continue;      /* loud_enough() deliberately not applied here */
            ok++;
            double e = fabs(cents(f, f0));
            if (e < 600.0 && e > w) w = e;
        }
        printf("%8.0f              %8.2f             %d / %d\n", peaks[p], w, ok, n);
    }

    /* 5. silence and noise must be rejected by loud_enough() */
    int rejected = 0;
    for (int s = 0; s < 6; s++) {
        make_block(100.0, mix[0], 0.0, 1, 60.0);   /* hum + noise only, about 130 mV p-p */
        rejected += !loud_enough((uint32_t)s);
    }
    printf("\nnoise-only blocks rejected by loud_enough: %d / 6\n", rejected);
    if (rejected != 6) { puts("FAIL quiet limit"); fails++; }

    puts(fails ? "\nRESULT: FAILED" : "\nRESULT: PASSED");
    return fails ? 1 : 0;
}
