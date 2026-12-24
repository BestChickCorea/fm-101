/* SPDX-License-Identifier: MPL-2.0 */
/* The Ear Trainer's judgement: every round can be heard (the engine renders both and they differ), begins far from its
 * target, can be won, isn't won by accident, and always has a hint that fits. */
#include "listen.h"
#include "fm_ear.h"
static fm_round_t r;
static patch_t swapped(const patch_t *p, int a, int b) { patch_t q = *p; fm_op_t t = q.op[a]; q.op[a] = q.op[b]; q.op[b] = t; return q; }
int main(void)
{
    uint32_t rng = 7, longest = 0; int seen[16] = {0}; double near_ = 1e9; int nk = 0;
    char t[FM_EAR_TEXT + 1];
    for (unsigned tier = 0; tier < 3; tier++) {
        unsigned far_ = 0, own = 100, bad = 0, winnable = 0, n = 400;
        for (unsigned i = 0; i < n; i++) {
            patch_t q; int guard = 0;
            fm_ear_deal(&r, tier, &rng); if (tier < 2) seen[r.kind]++;
            unsigned s0 = fm_ear_score(&r.start, &r); if (s0 > far_) far_ = s0;
            unsigned s1 = fm_ear_score(&r.target, &r); if (s1 < own) own = s1;
            if (!fm_patch_valid(&r.start) || !fm_patch_valid(&r.target)) bad++;
            /* follow the worst difference, as a listener who takes the hints would: it must lead home */
            q = r.start;
            while (fm_ear_score(&q, &r) < 100 && guard++ < 40) {
                int32_t w = fm_ear_worst(&q, &r); fm_ear_hint(&q, &r, t);
                if (strlen(t) > longest) longest = (uint32_t)strlen(t);
                if (w < 0 || strlen(t) < 12 || strlen(t) >= FM_EAR_TEXT || !strcmp(t, "They sound the same.")) { bad++; break; }
                { patch_t a; fm_ear_align(&q, &r, &a); q = a; }
                fm_param_set(&q, (uint32_t)w, fm_param_get(&r.target, (uint32_t)w));
                q.brightness = r.target.brightness, q.mod_decay = r.target.mod_decay;
            }
            if (fm_ear_score(&q, &r) < 85 && bad < 3) { bad++; int32_t w = fm_ear_worst(&q, &r); printf("         stuck: kind %u F%02u score %u at %s of OP %d\n", r.kind, r.factory + 1, fm_ear_score(&q, &r), w < 0 ? "-" : fm_param((uint32_t)w)->name, w / OP_N + 1); }
            winnable += fm_ear_score(&q, &r) >= 85;
        }
        char l[80]; snprintf(l, sizeof l, "tier %u: the best start scores", tier + 1); ok(far_ < 70, l, far_);
        snprintf(l, sizeof l, "tier %u: the target scores itself", tier + 1); ok(own == 100, l, own);
        snprintf(l, sizeof l, "tier %u: following the hints wins, of 400", tier + 1); ok(winnable == n && !bad, l, winnable);
    }
    for (int k = 0; k < 16; k++) if (!seen[k]) ok(0, "a kind of round is never dealt", k);
    ok(longest < FM_EAR_TEXT, "the longest hint", longest);
    for (unsigned k = 0; k < 16; k++) {      /* every kind, many draws: can it be heard at all? */
        double lo = 1e9;
        for (int i = 0; i < 24; i++) { do fm_ear_make(&r, k, &rng); while (fm_ear_score(&r.start, &r) >= 70); double d = differ(&r.start, &r.target); if (d < 5) { printf("         %.2f dB:", d); for (unsigned id = 0; id < P_N; id++) if (r.mask >> id & 1) { char a[16], b[16]; fm_param_text(&r.start, id, a); fm_param_text(&r.target, id, b); printf(" %s %s>%s", fm_param(id)->name, a, b); } printf(" (%u)\n", fm_ear_score(&r.start, &r)); } if (d < lo) lo = d; }
        if (lo < near_) near_ = lo, nk = (int)k;
        printf("       kind %-2u the closest pair is %.1f dB apart\n", k, lo);
    }
    ok(near_ > 3.0, "every round can be heard: the closest pair, dB", near_); (void)nk;
    {   /* the same sound by another route is the right answer */
        patch_t q; rng = 3; do fm_ear_make(&r, 1, &rng); while (r.start.op[1].level != 96 || r.target.op[1].level != 50);
        q = r.start; int best = 0; for (int b = 0; b < 128; b++) { q.brightness = (uint8_t)b; int s = (int)fm_ear_score(&q, &r); if (s > best) best = s; }
        ok(best >= 95, "an index matched with BRIGHTNESS counts", best);
        do fm_ear_make(&r, 15, &rng); while (r.target.op[1].ratio == r.target.op[2].ratio);
        q = swapped(&r.target, 1, 2); ok(fm_ear_score(&q, &r) == 100, "an organ with its harmonics on other operators counts", fm_ear_score(&q, &r));
        ok(differ(&q, &r.target) < .01, "and is the same sound, dB", differ(&q, &r.target));
        q = r.target; q.reverb_mix = 100, q.reverb_size = 100; ok(fm_ear_score(&q, &r) < 100, "a stray change is not free", fm_ear_score(&q, &r));
        q = r.target; q.op[0].vel = 90; q.gain = 80; ok(fm_ear_score(&q, &r) == 100, "velocity and output level are", fm_ear_score(&q, &r));
    }
    {   /* a factory sound is won with itself, never with another */
        unsigned top = 0;
        for (unsigned j = 1; j < FM_NFACTORY; j++) {
            memset(&r, 0, sizeof r); fm_patch_init(&r.start); fm_patch_factory(j, &r.target); r.tier = 2, r.factory = (uint8_t)j, r.mask = (1ull << P_N) - 1u;
            for (unsigned i = 0; i < FM_NFACTORY; i++) { patch_t q; fm_patch_factory(i, &q); if (i != j && fm_ear_score(&q, &r) > top) top = fm_ear_score(&q, &r); }
        }
        ok(top < FM_EAR_PASS, "no factory sound passes for another: the closest", top);
    }
    printf(fails ? "ear: %d FAILED\n" : "ear: all passed\n", fails);
    return fails != 0;
}
