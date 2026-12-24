/* SPDX-License-Identifier: MPL-2.0 */
/* The rhythm generator, against the engine: time, notes, and every one let go. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "fm_gen.h"
#define SR 44117.647f
static fm_mem_t mem;
static fm_t e;
static gen_t g;
static uint8_t p[GEN_NP];
static int fails;
static void ok(int good, const char *what, double got) { printf("  %s %-58s %g\n", good ? "ok" : "FAIL", what, got); fails += !good; }
static void fresh(int mode) { memset(&g, 0, sizeof g); fm_init(&e, &mem, SR); patch_t q; fm_patch_init(&q); fm_post_patch(&e, &q); gen_defaults(p); p[GEN_MODE] = (uint8_t)mode; }
static void run(unsigned blocks) { while (blocks--) { gen_audio(&g, &e, p, FM_BLOCK); fm_block(&e); } }
int main(void)
{
    unsigned i, k, bad, most;
    /* time: a minute at every rate and many tempos has exactly the steps it should, so it can't drift */
    static const double B[6] = {1, .5, 1. / 3, .25, 1. / 6, .125};
    double worst = 0;
    for (k = 0; k < 6; k++)
        for (i = 40; i <= 240; i += 25) {
            fresh(GEN_ARP); p[GEN_TEMPO] = (uint8_t)i; p[GA_RATE] = (uint8_t)k; gen_start(&g);
            const unsigned blocks = (unsigned)(60 * SR / FM_BLOCK);
            for (unsigned b = 0; b < blocks; b++) gen_audio(&g, &e, p, FM_BLOCK), e.v[0].note = -1;
            const double want = blocks * (double)FM_BLOCK / (SR * 60 / i * B[k]);
            if (fabs(g.notes - want) > worst) worst = fabs(g.notes - want);
        }
    ok(worst <= 1.5, "a minute at 54 speeds: notes out of place, at most", worst);
    /* every generator with every setting: notes in range, none more than the voices, all let go when it stops */
    bad = most = 0; unsigned stuck = 0, played = 0;
    for (int m = 0; m < 4; m++)
        for (k = GEN_TEMPO; k < GEN_NP; k++)
            for (int v = gen_param(k)->lo; v <= gen_param(k)->hi; v += k == GEN_TEMPO ? 20 : 1) {
                fresh(m); p[k] = (uint8_t)v; bad += !gen_valid(p);
                gen_chord(&g, 41, 1); gen_chord(&g, 79, 0); gen_chord(&g, 60, 0); gen_start(&g);
                for (i = 0; i < 700; i++) { run(1); if (g.non > most) most = g.non; for (unsigned j = 0; j < g.non; j++) bad += g.on[j] > 127; }
                played += g.notes; g.run = 0; run(2);
                for (i = 0; i < FM_VOICES; i++) stuck += e.v[i].note >= 0 && e.v[i].gate;
                stuck += g.non;
            }
    ok(!bad && most <= FM_VOICES, "every value of every setting: at most this many notes", most);
    ok(!stuck && played > 5000, "all let go when it stops: notes played", played);
    /* the patterns */
    uint8_t l[GEN_LIST]; fresh(GEN_ARP); gen_chord(&g, 67, 1); gen_chord(&g, 60, 0); gen_chord(&g, 64, 0);
    p[GA_PAT] = 2; k = gen_arp_list(&g, p, l); ok(k == 4 && l[0] == 60 && l[2] == 67 && l[3] == 64, "up-down doesn't play its ends twice", k);
    p[GA_PAT] = 4; gen_arp_list(&g, p, l); ok(l[0] == 67 && l[1] == 60, "as played keeps the order", l[0]);
    gen_chord(&g, 50, 1); ok(g.nheld == 1 && g.held[0] == 50, "a new chord takes the place of the last", g.nheld);
    /* euclid: as many hits as asked, no two gaps more than one step apart */
    for (bad = 0, i = 1; i <= 16; i++) for (k = 1; k <= i; k++) for (unsigned r = 0; r < 16; r++) {
        unsigned n = 0, lo = 99, hi = 0, last = 0, first = 99;
        for (unsigned j = 0; j < i; j++) if (gen_euclid_hit(j, i, k, r)) { if (n++) { unsigned d = j - last; if (d < lo) lo = d; if (d > hi) hi = d; } else first = j; last = j; }
        { unsigned d = first + i - last; if (d < lo) lo = d; if (d > hi) hi = d; }
        bad += n != k || hi - lo > 1;
    }
    ok(!bad, "euclid: every rhythm has its hits, as even as can be", bad);
    /* turing: locked, it repeats after its length and is a melody at every length */
    unsigned dull = 0;
    for (bad = 0, k = 2; k <= 16; k++) {
        fresh(GEN_TURING); p[GT_LEN] = (uint8_t)k; p[GT_CHANGE] = 0; gen_start(&g);
        int n[64], c = 0, same = 1; unsigned had = 0;
        while (c < 64) { gen_audio(&g, &e, p, FM_BLOCK); if (g.notes != had) had = g.notes, n[c++] = g.last; }
        for (int j = 0; j + (int)k < 64; j++) bad += n[j] != n[j + (int)k];
        for (int j = 1; j < (int)k; j++) same &= n[j] == n[0];
        dull += (unsigned)same;
    }
    ok(!bad, "turing, locked: it repeats exactly at every length", bad); ok(!dull, "and is never one note over and over", dull);
    /* chords: a chord a bar, each in its place */
    fresh(GEN_CHORDS); p[GC_RHY] = 0; gen_start(&g); char t[113], nm[8]; gen_chord_name(p, 2, nm);
    ok(!strcmp(nm, "Am"), "POP in C: its third chord is Am", gen_prog_len(p));
    run((unsigned)(SR * 60 / 110 * 4 * 4 / FM_BLOCK) - 2); ok(g.notes == 12, "four bars, four chords of three", g.notes);
    /* words */
    for (bad = most = 0, k = 0; k < GEN_NP; k++) for (int v = gen_param(k)->lo; v <= gen_param(k)->hi; v++) {
        gen_defaults(p); p[k] = (uint8_t)v; gen_text(k, v, t); bad += !t[0] || strlen(t) > 11;
        for (unsigned o = 0; o < 17; o++) { p[GC_KEY] = k == GC_KEY ? (uint8_t)v : (uint8_t)(o % 12); if (k != GE_STEPS) p[GE_STEPS] = (uint8_t)(o % 16 + 1); gen_coach(p, k, t); if (strlen(t) > most) most = (unsigned)strlen(t); bad += strlen(t) < 5; }
    }
    ok(!bad && most <= 112, "every value has words, the longest", most);
    printf(fails ? "generator: %d FAILED\n" : "generator: all passed\n", fails);
    return fails != 0;
}
