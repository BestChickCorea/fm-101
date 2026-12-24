/* SPDX-License-Identifier: MPL-2.0 */
/* Two patches, played and heard: how far apart they are. For the Ear Trainer's and the lessons' tests. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fm_engine.h"
#define SR 44117.647f
static fm_mem_t m; static fm_t e; static int fails;
static void ok(int c, const char *n, double v) { printf("%s %-62s %.4g\n", c ? "  ok" : "FAIL", n, v); fails += !c; }
/* what the ear gets: the level in 28 third-octave bands, in 28 slices of a held note and its tail */
static int note_ = 60, vel_ = 100, gate_ = 310; static double floor_ = -60;     /* what is played: a test may change it */
static double moment;                                /* differ() also leaves the most different slice's mean here */
enum { B = 28, S = 28, L = 2048 };
static void fft(double *re, double *im)
{
    for (int i = 1, j = 0; i < L; i++) { int k = L >> 1; for (; j & k; k >>= 1) j ^= k; j ^= k; if (i < j) { double a = re[i]; re[i] = re[j], re[j] = a; a = im[i], im[i] = im[j], im[j] = a; } }
    for (int n = 2; n <= L; n *= 2) for (int i = 0; i < L; i += n) for (int k = 0; k < n / 2; k++) {
        double c = cos(2 * M_PI * k / n), s = -sin(2 * M_PI * k / n), x = re[i + k + n / 2] * c - im[i + k + n / 2] * s, y = re[i + k + n / 2] * s + im[i + k + n / 2] * c;
        re[i + k + n / 2] = re[i + k] - x, im[i + k + n / 2] = im[i + k] - y, re[i + k] += x, im[i + k] += y; }
}
static void listen_(const patch_t *p, float o[S][B])
{
    static float x[S * L + 128]; int n = 0;
    fm_init(&e, &m, SR); fm_post_patch(&e, p); fm_block(&e); fm_post_note(&e, note_, vel_);
    for (int b = 0; n < S * L; b++) { if (b == gate_) fm_post_note(&e, note_, 0); fm_block(&e); memcpy(x + n, e.l, 512); n += 128; }
    for (int s = 0; s < S; s++) {
        static double re[L], im[L]; double pw[B] = {0};
        for (int i = 0; i < L; i++) re[i] = x[s * L + i] * (.5 - .5 * cos(2 * M_PI * i / L)), im[i] = 0;
        fft(re, im);
        for (int k = 3; k < L / 2; k++) { int b = (int)(3 * log2(k * SR / L / 60.)); if (b >= 0 && b < B) pw[b] += re[k] * re[k] + im[k] * im[k]; }
        for (int b = 0; b < B; b++) o[s][b] = (float)fmax(floor_, 10 * log10(pw[b] / (L * L / 16.) + 1e-12));
    }
}
static int down(const void *a, const void *b) { float d = *(const float *)b - *(const float *)a; return d > 0 ? 1 : d < 0 ? -1 : 0; }
static double differ(const patch_t *a, const patch_t *b)     /* the mean of the tenth of it all that differs most, dB */
{
    static float x[S][B], y[S][B], d[S * B]; double t = 0; listen_(a, x); listen_(b, y);
    moment = 0;
    for (int s = 0; s < S; s++) { double q = 0; for (int i = 0; i < B; i++) q += fabsf(x[s][i] - y[s][i]) / B; if (q > moment) moment = q; }
    for (int s = 0; s < S; s++) for (int i = 0; i < B; i++) d[s * B + i] = fabsf(x[s][i] - y[s][i]);
    qsort(d, S * B, sizeof d[0], down); for (int i = 0; i < S * B / 10; i++) t += d[i]; return t / (S * B / 10);
}
