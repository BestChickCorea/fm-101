/* SPDX-License-Identifier: MPL-2.0 */
/* The course: every parameter is taught, every step starts off its target and can be heard to change, every text fits,
 * and the live coach never says a control is doing nothing in the step that teaches it. */
#include "listen.h"
#include "fm_lessons.h"
#include "fm_coach.h"
#include "fm_ear.h"
int main(void)
{
    int steps = 0, aims = 0, taught[P_N] = {0}, kinds[OP_N] = {0}; double low = 1e9;
    for (unsigned c = 0; c < FM_CHAPTERS; c++) {
        const fm_chapter_t *h = fm_chapter(c);
        if (h->n < 3 || h->n > FM_STEPS_MAX) ok(0, h->title, h->n);
        for (unsigned s = 0; s < h->n; s++) {
            const fm_step_t *t = &h->s[s]; patch_t a, b; char n[90]; steps++;
            snprintf(n, sizeof n, "%u.%u %s", c + 1, s + 1, h->title);
            fm_lesson_state(c, s, &a, &b);
            if (!fm_patch_valid(&a) || !fm_patch_valid(&b)) ok(0, n, 0);
            if (strlen(t->text) > FM_LESSON_TEXT || strlen(t->done) > FM_LESSON_TEXT || (t->type != LS_LOOK && !*t->done)) { printf("FAIL %s: text %zu, %zu\n", n, strlen(t->text), strlen(t->done)); fails++; }
            if (t->type == LS_TARGET) {
                int id = t->to.p, d = abs(fm_param_get(&a, (unsigned)id) - fm_param_get(&b, (unsigned)id)); char say[FM_COACH_MAX + 1], v[16]; double heard; aims++;
                taught[id]++; if (id < P_ALGO) kinds[id % OP_N]++;
                if (fm_param_get(&b, (unsigned)id) != t->to.v) { printf("FAIL %s: target out of range\n", n); fails++; }
                if (d <= 2 * fm_lesson_slack((unsigned)id)) { printf("FAIL %s: starts on its target\n", n); fails++; }
                fm_coach(&b, (unsigned)id, say); fm_param_text(&b, (unsigned)id, v);
                if (strstr(say, "nothing yet") || strstr(say, "waits") || strstr(say, "can't be heard") || strstr(say, "won't hear") || strstr(say, "Waiting")) { printf("FAIL %s: the coach says \"%s\"\n", n, say); fails++; }
                if (id != P_MONO && id != P_GLIDE) {
                    const int k = id < P_ALGO ? id % OP_N : -1, space = id >= P_DLY_TIME && id <= P_REV_MIX;
                    vel_ = k == OP_VEL ? 40 : 100, note_ = k == OP_FIXED ? 72 : 60, gate_ = space ? 20 : 310, floor_ = space ? -80 : -60;
                    heard = differ(&a, &b); if (moment > heard) heard = moment; if (heard < low) low = heard;
                    if (heard < 3) { printf("FAIL %s: only %.1f dB apart\n", n, heard); fails++; }
                    printf("       %-24s %-10s %-9s %5.1f dB\n", n, fm_param((unsigned)id)->name, v, heard);
                }
            } else if (t->type == LS_FIX) {
                fm_round_t r; r.start = a; r.target = b; r.tier = 2; r.mask = 0;
                for (unsigned i = 0; i < P_N; i++) if (fm_param_get(&a, i) != fm_param_get(&b, i)) r.mask |= 1ull << i;
                ok(fm_ear_score(&a, &r) < 60 && fm_ear_score(&b, &r) == 100, n, fm_ear_score(&a, &r));
            }
        }
    }
    for (unsigned i = P_ALGO; i < P_N; i++) if (!taught[i]) { printf("FAIL %s is never taught\n", fm_param(i)->name); fails++; }
    for (unsigned i = 0; i < OP_N; i++) if (!kinds[i]) { printf("FAIL %s is never taught\n", fm_param(i)->name); fails++; }
    for (unsigned rt = 0; rt < FM_NRATIOS; rt++) {      /* "its own pitch almost vanishes": only where the engine agrees */
        patch_t p; char say[FM_COACH_MAX + 1]; double f = 440 * pow(2, -9 / 12.), a[2]; static int said;
        fm_patch_factory(0, &p); p.algo = 1; p.op[0].s = p.op[1].s = 127; p.op[1].ratio = (uint8_t)rt;
        for (int k = 0; k < 2; k++) {
            double c = 0, s = 0; p.op[1].level = k ? 70 : 0; fm_init(&e, &m, SR); fm_post_patch(&e, &p); fm_block(&e); fm_post_note(&e, 60, 100);
            for (int b = 0; b < 60; b++) fm_block(&e);
            for (int b = 0, n = 0; b < 256; b++) { fm_block(&e); for (int i = 0; i < 128; i++, n++) { double w = .5 - .5 * cos(2 * M_PI * n / 32768.); c += w * e.l[i] * cos(2 * M_PI * f * n / SR), s += w * e.l[i] * sin(2 * M_PI * f * n / SR); } }
            a[k] = sqrt(c * c + s * s);
        }
        fm_coach(&p, P_OP(1, OP_LEVEL), say); said += strstr(say, "vanishes") != 0;
        if (strstr(say, "vanishes") && a[1] > .1 * a[0]) { printf("FAIL the coach says it vanishes at x%.2f, but %.0f %% is left\n", fm_ratio_at(rt), 100 * a[1] / a[0]); fails++; }
        if (rt + 1 == FM_NRATIOS) ok(said > 20, "where the coach says a carrier vanishes, it does; ratios", said);
    }
    {   /* lesson 8: on the FM-1's own keys, evened out (52 .. 112), a tap and a firm press are plainly apart */
        static float x[S][B], y[S][B]; patch_t a, b; double q, most = 0; fm_lesson_state(7, 0, &a, &b); floor_ = -60, gate_ = 310, note_ = 60;
        vel_ = 52; listen_(&b, x); vel_ = 112; listen_(&b, y);
        for (int s = 0; s < S; s++) { q = 0; for (int i = 0; i < B; i++) q += fabsf(x[s][i] - y[s][i]) / B; if (q > most) most = q; }
        ok(most > 4, "a light and a firm key are apart in lesson 8, dB", most);
        {   /* F02: its tine (above 1.5 kHz) against its body, just after the strike */
            double t[2]; fm_patch_factory(1, &b);
            for (int k = 0; k < 2; k++) { double lo = 0, hi = 0; vel_ = k ? 112 : 52; listen_(&b, x); for (int i = 0; i < B; i++) *(i < 14 ? &lo : &hi) += pow(10, x[1][i] / 10); t[k] = 10 * log10(hi / lo); }
            ok(t[1] - t[0] > 6, "F02's tine stands out more under a firm key, dB", t[1] - t[0]);
        }
        vel_ = 100;
    }
    ok(low >= 3, "every change is heard: the smallest, dB", low);
    printf(fails ? "lessons: %d FAILED\n" : "lessons: %d steps in 15 chapters, %d targets, all passed\n", fails ? fails : steps, aims);
    return fails != 0;
}
