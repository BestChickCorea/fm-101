/* SPDX-License-Identifier: MPL-2.0 */
/* The factory bank as a player meets it: each sound its own, and right on every part of the keyboard. What it can't say is
 * whether a sound is good: that takes ears. */
#include "listen.h"
static float buf[88200];
/* a note of 0.6 s and what follows: its loudest tenth, its brightness (spectrum's centre, as a harmonic number), its peak */
static double hear(const patch_t *p, int note, int vel, double *centre, double *peak)
{
    int n = 0; double best = 0, acc = 0, lp = 0; *peak = 0;
    fm_init(&e, &m, SR); fm_post_patch(&e, p); fm_block(&e); fm_post_note(&e, note, vel);
    for (int b = 0; n + 128 <= 60000; b++) { if (b == 207) fm_post_note(&e, note, 0); fm_block(&e); memcpy(buf + n, e.l, 512); n += 128;
        for (int i = 0; i < 128; i++) { double x = e.l[i]; lp += .0071 * (x - lp); acc += (x - lp) * (x - lp); *peak = fmax(*peak, fabs(x)); }
        if (b % 34 == 33) best = fmax(best, acc / (34 * 128)), acc = 0; }
    static double re[L], im[L]; double t = 0, w = 0;
    for (int k = 0; k < 4; k++) { for (int i = 0; i < L; i++) re[i] = buf[2000 + k * 5000 + i] * (.5 - .5 * cos(2 * M_PI * i / L)), im[i] = 0; fft(re, im);
        for (int i = 2; i < L / 2; i++) { double a = sqrt(re[i] * re[i] + im[i] * im[i]); t += a, w += a * i; } }
    *centre = t > 0 ? w / t * SR / L / (440 * pow(2, (note - 69) / 12.)) : 0;
    return 10 * log10(best + 1e-12);
}
int main(void)
{
    static patch_t f[FM_NFACTORY]; double c, pk; int alike = 0;
    for (unsigned i = 0; i < FM_NFACTORY; i++) fm_patch_factory(i, &f[i]);
    printf("factory bank: level at C2 C3 C4 C5 C6 C7, brightness at C4 light and firm, and the sound most like it\n");
    for (unsigned i = 0; i < FM_NFACTORY; i++) {
        double lv[6], soft, firm, near_ = 1e9; unsigned who = 0; const int bass = f[i].category == CAT_BASS, drum = f[i].category == CAT_DRUM;
        for (int k = 0; k < 6; k++) { lv[k] = hear(&f[i], 36 + 12 * k, 100, &c, &pk); if (pk > .9) ok(0, f[i].name, pk); }
        hear(&f[i], 60, 56, &soft, &pk); hear(&f[i], 60, 110, &firm, &pk);
        note_ = bass ? 41 : 60;
        for (unsigned j = 0; j < FM_NFACTORY; j++) if (j != i) { double d = differ(&f[i], &f[j]); if (d < near_) near_ = d, who = j; }
        printf("  F%02u %-11s %4.0f %4.0f %4.0f %4.0f %4.0f %4.0f   %4.1f %4.1f   %4.1f dB from F%02u %s\n", i + 1, f[i].name, lv[0], lv[1], lv[2], lv[3], lv[4], lv[5], soft, firm, near_, who + 1, f[who].name);
        if (near_ < 6) ok(0, "too much like another", near_), alike++;
        for (int k = bass ? 0 : 1; k < (bass ? 3 : 5) && !drum; k++) if (lv[k] < lv[bass ? 0 : 2] - 14 || lv[k] > lv[bass ? 0 : 2] + 8) ok(0, "a part of the keyboard is out of balance", 36 + 12 * k);
    }
    ok(!alike, "every sound is its own", FM_NFACTORY);
    printf(fails ? "bank: %d FAILED\n" : "bank: all passed\n", fails);
    return fails != 0;
}
