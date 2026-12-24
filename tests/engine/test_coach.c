/* SPDX-License-Identifier: MPL-2.0 */
/* The coach has something to say for every parameter at every value in every wiring, it always fits, and it changes with
 * the value: a parameter whose text never changes is only a label. Also dumps its phrases (argv[1]). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fm_coach.h"
int main(int argc, char **argv)
{
    int fails = 0, longest = 0; long said = 0; FILE *f = argc > 1 ? fopen(argv[1], "w") : 0;
    for (unsigned id = 0; id < P_N; id++) {
        char last[128] = "", t[FM_COACH_MAX + 1]; int kinds = 0;
        for (int a = 0; a < 5; a++) for (int lv = 0; lv < 2; lv++) for (int v = fm_param(id)->min; v <= fm_param(id)->max; v++) {
            patch_t p; char val[24]; fm_patch_init(&p); p.algo = (uint8_t)a; p.lfo_depth = lv ? 50 : 0; p.delay_mix = p.reverb_mix = lv ? 50 : 0;
            for (int o = 0; o < 3; o++) p.op[o].level = lv ? 90 : 0, p.op[o].s = 60;
            if (id < P_ALGO && id % OP_N == OP_HZ) p.op[id / OP_N].fixed = 1;
            fm_param_set(&p, id, v); fm_coach(&p, id, t); fm_param_text(&p, id, val); said++;
            int n = (int)strlen(t); if (n > longest) longest = n;
            if (n < 8 || n >= (int)FM_COACH_MAX || (t[n - 1] != '.')) { printf("FAIL %s %s: \"%s\"\n", fm_param(id)->name, val, t); fails++; }
            if (strlen(val) > 11) { printf("FAIL value text %s\n", val); fails++; }
            if (strcmp(t, last)) { kinds++; strcpy(last, t); if (f && lv) fprintf(f, "%-10s %-9s algo %d  %s\n", fm_param(id)->name, val, a + 1, t); }
        }
        if (kinds < 2) { printf("FAIL %s always says the same\n", fm_param(id)->name); fails++; }
    }
    if (f) fclose(f);
    printf("coach: %ld states, %d parameters, longest line %d, %s\n", said, P_N, longest, fails ? "FAILED" : "all passed");
    return fails != 0;
}
