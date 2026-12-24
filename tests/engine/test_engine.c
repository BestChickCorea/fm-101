/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101's engine on the computer: what FM theory says it should do, and what a player would hear going wrong. */
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fm_engine.h"
#define SR 44117.647
static fm_mem_t ma, mb;
static fm_t ea, eb;
static int fails;
static void ok(int c, const char *n, double got) { printf("%s %-58s %.6g\n", c ? "  ok" : "FAIL", n, got); fails += !c; }
#define N 65536
static float buf[N + 512];
static void render(fm_t *e, float *o, int n) { for (int i = 0; i < n; i += 128) { fm_block(e); memcpy(o + i, e->l, 512); } }
/* amplitude at hz, Blackman-Harris window */
static double bin(const float *x, int n, double hz)
{
    double re = 0, im = 0, ws = 0;
    for (int i = 0; i < n; i++) {
        double t = 2 * M_PI * i / n, w = .35875 - .48829 * cos(t) + .14128 * cos(2 * t) - .01168 * cos(3 * t), p = 2 * M_PI * hz * i / SR;
        re += w * x[i] * cos(p), im += w * x[i] * sin(p), ws += w;
    }
    return 2 * sqrt(re * re + im * im) / ws;
}
static patch_t plain(int algo)
{
    patch_t p;
    fm_patch_init(&p);
    p.algo = (uint8_t)algo;
    for (int o = 0; o < 3; o++) p.op[o].level = 0, p.op[o].ratio = 3, p.op[o].s = 127, p.op[o].a = 0, p.op[o].vel = 0;
    p.op[0].level = 127;
    return p;
}
static void load(fm_t *e, fm_mem_t *m, patch_t *p) { fm_init(e, m, (float)SR); fm_patch_seal(p); fm_post_patch(e, p); }

static atomic_int job, done_;
static void *worker(void *a) { (void)a; for (;;) { int j; while (!(j = atomic_load(&job))) sched_yield(); if (j == 9) return 0;
    atomic_store(&job, 0); if (j == 1) fm_voices(&eb, 1); else fm_reverb(&eb, 1); atomic_store(&done_, 1); } }
static void two(void)
{
    fm_begin(&eb);
    atomic_store(&done_, 0), atomic_store(&job, 1); fm_voices(&eb, 0); while (!atomic_load(&done_)) sched_yield();
    if (fm_mix(&eb)) { atomic_store(&done_, 0), atomic_store(&job, 2); fm_reverb(&eb, 0); while (!atomic_load(&done_)) sched_yield(); }
    fm_end(&eb);
}
static void rnd(patch_t *p) { for (unsigned i = 0; i < P_N; i++) { const fm_param_t *q = fm_param(i); fm_param_set(p, i, q->min + rand() % (q->max - q->min + 1)); } }

/* energy that is not at any |c + k m|: folded back, or noise. dB under the whole */
static double folded(int note, int ratio, int level, double *index)
{
    patch_t p = plain(1);
    double f = 440 * pow(2, (note - 69) / 12.), m, tot = 0, bad = 0, w[N / 16];
    enum { L = N / 16 };
    p.op[1].ratio = (uint8_t)ratio, p.op[1].level = (uint8_t)level;
    m = f * fm_ratio_at((uint32_t)ratio);
    load(&ea, &ma, &p); fm_post_note(&ea, note, 127); render(&ea, buf, 16384); render(&ea, buf, L);
    *index = ea.v[0].amp[1] * 2 * M_PI;
    (void)w;
    for (int b = 8; b < (int)(16000 / SR * L); b++) {     /* what people hear */
        double hz = b * SR / L, a = bin(buf, L, hz), near = 1e9;
        for (int k = -60; k <= 60; k++) { double h = fabs(f + k * m); near = fmin(near, fabs(h - hz)); }
        tot += a * a; if (near > 5 * SR / L) bad += a * a;
    }
    return 10 * log10(bad / tot + 1e-15);
}

int main(int argc, char **argv)
{
    const char *outdir = argc > 1 ? argv[1] : 0;
    srand(101);
    {   /* pitch: a sine at A4, by its phase over 1.3 s */
        patch_t p = plain(0); double a, b2, d = 0;
        load(&ea, &ma, &p); fm_post_note(&ea, 69, 100); render(&ea, buf, 4096); render(&ea, buf, N);
        a = bin(buf, N, 440), b2 = 0;
        for (double h = 439.9; h < 440.1; h += .01) { double v = bin(buf, N, h); if (v > b2) b2 = v, d = h; }
        ok(fabs(d - 440) < .025, "A4 is 440 Hz", d);
        double h2 = 0; for (int k = 2; k < 12; k++) h2 = fmax(h2, bin(buf, N, 440. * k));
        ok(20 * log10(h2 / a) < -85, "a sine is clean: its worst harmonic, dB", 20 * log10(h2 / a));
    }
    for (int al = 1; al <= 1; al++) {   /* sidebands follow the Bessel functions (Chowning) */
        patch_t p = plain(al); double worst = 0, c = 1046.5, m = 1046.5 * 2.76;
        p.op[1].ratio = 13; p.op[1].level = 78;         /* x2.76 at C5... */
        double f = 440 * pow(2, (72 - 69) / 12.), I = fm_index_at(78), ref; (void)c; (void)m;
        load(&ea, &ma, &p); fm_post_note(&ea, 72, 127); render(&ea, buf, 8192); render(&ea, buf, N);
        ref = bin(buf, N, f) / fabs(jn(0, I));
        for (int k = -4; k <= 4; k++) { double e = bin(buf, N, fabs(f + k * 2.76 * f)) / ref - fabs(jn(abs(k), I)); worst = fmax(worst, fabs(e)); }
        ok(worst < .004, "sidebands match the Bessel functions, worst error", worst);
    }
    {   /* deep modulation and feedback do not move the pitch: harmonics stay on multiples of the key */
        patch_t p = plain(4); double in = 0, all = 0; double f = 440 * pow(2, (48 - 69) / 12.);
        p.op[1].level = 100, p.op[2].level = 80, p.feedback = 60;
        load(&ea, &ma, &p); fm_post_note(&ea, 48, 127); render(&ea, buf, 8192); render(&ea, buf, N);
        for (int k = 1; k < 60; k++) { double a = bin(buf, N, k * f); in += a * a; }
        for (int i = 0; i < N; i++) all += buf[i] * buf[i];
        ok(in / (2 * all / N) > .97, "a deep stack with feedback stays on the key's harmonics", in / (2 * all / N));
    }
    for (int c = 0; c < 2; c++) {   /* feedback: a saw at 80 % (harmonic n at 1/n), noise at 100 % */
        double f = 440 * pow(2, (45 - 69) / 12.), e = 0, all = 0, in = 0;
        patch_t p = plain(0); p.op[0].level = 0, p.op[2].level = 127, p.feedback = c ? 127 : 101;
        load(&ea, &ma, &p); fm_post_note(&ea, 45, 127); render(&ea, buf, 8192); render(&ea, buf, 32768);
        double h1 = bin(buf, 32768, f);
        for (int k = 1; k < 100; k++) { double a = bin(buf, 32768, k * f); in += a * a / 2; if (k > 1 && k < 9) e += fabs(20 * log10(a / h1 * k)) / 7; }
        for (int i = 0; i < 32768; i++) all += buf[i] * buf[i] / 32768;
        if (!c) ok(e < 3, "feedback at 80 % is a saw: mean error, dB", e), ok(in / all > .9, "and in tune: its share on the harmonics", in / all);
        else ok(in / all < .5, "feedback at 100 % is mostly noise: share on the harmonics", in / all);
    }
    {   /* the guard: no folding worth hearing anywhere on the keyboard */
        double worst = -200, idx; int wn = 0, wr = 0;
        static const int R[] = {3, 10, 13, 17, 27, 32, 47};
        for (int n = 36; n <= 103; n += 7) for (unsigned r = 0; r < 7; r++) {
            double d = folded(n, R[r], 127, &idx); if (d > worst) worst = d, wn = n, wr = R[r]; }
        ok(worst < -50, "folded energy at full index, every register and ratio, dB", worst);
        printf("       (note %d, ratio %.2f)\n", wn, fm_ratio_at((uint32_t)wr));
        folded(60, 10, 127, &idx); ok(fabs(idx - 8) < .02, "middle C at ratio 2 keeps its whole index", idx);
        folded(84, 27, 127, &idx); ok(idx < 3, "C6 at ratio 7 is held back", idx);
    }
    {   /* one core and two: the same, bit for bit */
        pthread_t t; long diff = 0; pthread_create(&t, 0, worker, 0);
        fm_init(&ea, &ma, (float)SR); fm_init(&eb, &mb, (float)SR);
        for (int b = 0; b < 12000; b++) {
            if (b % 300 == 0) { patch_t p; fm_patch_factory((uint32_t)rand() % 16, &p); if (b % 600 == 0) rnd(&p); p.reverb_mix |= 40; fm_patch_seal(&p); fm_post_patch(&ea, &p); fm_post_patch(&eb, &p); }
            if (b % 17 == 0) { int n = 30 + rand() % 60, v = rand() % 3 ? 1 + rand() % 127 : 0; fm_post_note(&ea, n, v); fm_post_note(&eb, n, v); }
            fm_block(&ea); two();
            diff += memcmp(ea.l, eb.l, sizeof ea.l) != 0 || memcmp(ea.r, eb.r, sizeof ea.r) != 0;
        }
        atomic_store(&job, 9); pthread_join(t, 0);
        ok(diff == 0, "two cores make the same sound as one (12,000 blocks)", (double)diff);
        int d = 0; patch_t p = plain(0); load(&ea, &ma, &p); for (int i = 0; i < 8; i++) fm_post_note(&ea, 48 + i, 99); fm_block(&ea); fm_block(&ea);
        d = ea.ndeal[0] - ea.ndeal[1]; ok(ea.ndeal[0] == 4 && !d, "eight voices: four a core", ea.ndeal[0]);
    }
    {   /* any patch, any notes: finite and never past full scale */
        int bad = 0; float pk = 0; fm_init(&ea, &ma, (float)SR);
        for (int b = 0; b < 40000; b++) {
            if (b % 60 == 0) { patch_t p; fm_patch_init(&p); rnd(&p); fm_patch_seal(&p); if (!fm_patch_valid(&p)) bad++; fm_post_patch(&ea, &p); }
            if (b % 7 == 0) fm_post_note(&ea, rand() % 128, rand() % 2 ? rand() % 128 : 0);
            if (b % 5000 == 77) ea.shed = 1;
            fm_block(&ea); for (int i = 0; i < 128; i++) { if (!isfinite(ea.l[i]) || !isfinite(ea.r[i])) bad++; pk = fmaxf(pk, fabsf(ea.l[i])); }
        }
        ok(!bad && pk <= 1, "random patches: finite, within full scale, peak", pk);
    }
    {   /* clicks: energy above 8 kHz from low sines, when a voice is taken, a wiring or a patch changes, or one is shed */
        const char *what[] = {"a ninth note takes a voice", "the algorithm changes under a note", "a patch changes under a note", "a voice is shed", "mono retrigger", "a hush, reverb and all"};
        for (int c = 0; c < 6; c++) {
            patch_t p = plain(0); float mx = 0, base = 0; double ph1 = 0, ph2 = 0;
            for (int o = 0; o < 3; o++) p.op[o].a = 30, p.op[o].r = 40;
            if (c == 5) p.reverb_mix = 90;
            load(&ea, &ma, &p);
            for (int i = 0; i < (c == 0 || c == 3 ? 8 : 1); i++) fm_post_note(&ea, 36 + i, 100);
            for (int b = 0; b < 400; b++) {
                if (b == 200) { if (c == 0) fm_post_note(&ea, 50, 100); if (c == 1) ea.patch.algo = 4;
                    if (c == 2) { patch_t q; fm_patch_factory(3, &q); q.op[0].a = q.op[1].a = q.op[2].a = 40; q.chorus = q.reverb_mix = 0; fm_patch_seal(&q); fm_post_patch(&ea, &q); }
                    if (c == 3) ea.shed = 1; if (c == 5) fm_hush(&ea); if (c == 4) { fm_post_note(&ea, 36, 0); fm_post_note(&ea, 36, 100); } }
                fm_block(&ea);
                for (int i = 0; i < 128; i++) { double x = ea.l[i], h = x - 2 * ph1 + ph2; ph2 = ph1, ph1 = x;
                    if (b > 150 && b < 199) base = fmaxf(base, (float)fabs(h)); if (b >= 200 && b < 230) mx = fmaxf(mx, (float)fabs(h)); }
            }
            ok(mx < .004, what[c], mx); (void)base;
        }
    }
    {   /* a note played right after a hush sounds; one waiting from before it doesn't */
        patch_t p = plain(0); load(&ea, &ma, &p); fm_post_note(&ea, 40, 99); fm_block(&ea); fm_post_note(&ea, 50, 99); fm_hush(&ea); fm_post_note(&ea, 60, 99);
        for (int b = 0; b < 4; b++) fm_block(&ea);
        int n60 = 0; for (int i = 0; i < 8; i++) n60 += ea.v[i].note == 60;
        ok(fm_active(&ea) == 1 && n60 == 1, "after a hush only the new note sounds", fm_active(&ea));
    }
    {   /* the flash may be written: not under a note, not under its echoes, soon after both */
        patch_t p = plain(0); int b, ech = 0; p.delay_mix = 110, p.delay_time = 127, p.reverb_mix = 60;
        load(&ea, &ma, &p); ok(fm_quiet(&ea), "quiet at power-on", 1);
        fm_post_note(&ea, 60, 100); ok(!fm_quiet(&ea), "not quiet with a note waiting", 0);
        for (b = 0; b < 100; b++) fm_block(&ea);
        ok(!fm_quiet(&ea), "not quiet under a note", 0); fm_post_note(&ea, 60, 0);
        for (b = 0; b < 40000 && !fm_quiet(&ea); b++) { fm_block(&ea); if (!fm_active(&ea)) for (int i = 0; i < 128; i++) ech += fabsf(ea.l[i]) > .001f; }
        ok(ech > 1000 && b < 40000, "quiet once the echoes are gone, seconds", b * 128 / SR);
        float after = 0; for (int k = 0; k < 2000; k++) { fm_block(&ea); for (int i = 0; i < 128; i++) after = fmaxf(after, fabsf(ea.l[i])); }
        ok(after < FM_FLOOR, "and nothing is heard after that", after);
    }
    printf("factory sounds: loudest 100 ms of a C triad, dB (after a 100 Hz high-pass)\n");
    for (int i = 0; i < (int)FM_NFACTORY; i++) {
        patch_t p; double best = 0, acc = 0, lp = 0, pk = 0; char t[128]; FILE *f = 0; int n = 0;
        static short pcm[2 * 128 * 1100];
        fm_patch_factory((uint32_t)i, &p); if (!fm_patch_valid(&p)) ok(0, "a factory patch is valid", i);
        load(&ea, &ma, &p); { static const int C[3] = {60, 64, 67}; int lo = p.category == CAT_BASS ? 24 : 0; for (int k = 0; k < (p.mono ? 1 : 3); k++) fm_post_note(&ea, C[k] - lo, 100); }
        for (int b = 0; b < 1100; b++) { if (b == 520) fm_post_note(&ea, p.mono ? 60 : 60, 0), fm_all_off(&ea); fm_block(&ea);
            for (int s = 0; s < 128; s++, n++) { double x = ea.l[s]; lp += .0141 * (x - lp); acc += (x - lp) * (x - lp); pk = fmax(pk, fabs(x)); pcm[2 * n] = (short)(ea.l[s] * 32000); pcm[2 * n + 1] = (short)(ea.r[s] * 32000); }
            if (b % 34 == 33) { if (b < 520) best = fmax(best, acc / (34 * 128)); acc = 0; } }
        printf("LEVEL %d %-11s %.1f peak %.2f\n", i, p.name, 10 * log10(best), pk);
        { const double off = 10 * log10(best) - (p.category == CAT_BASS ? -20 : -17); if (fabs(off) > .6 || pk > .8) ok(0, "a factory sound is level with the others", off); }
        if (outdir) { snprintf(t, sizeof t, "%s/F%02d.wav", outdir, i + 1); f = fopen(t, "wb"); if (f) { unsigned d = (unsigned)n * 4, h[11] = {0x46464952, d + 36, 0x45564157, 0x20746d66, 16, 0x20001, 44118, 176472, 0x100004, 0x61746164, d}; fwrite(h, 4, 11, f); fwrite(pcm, 4, (size_t)n, f); fclose(f); } }
    }
    printf(fails ? "%d FAILED\n" : "engine: all passed\n", fails);
    return fails != 0;
}
