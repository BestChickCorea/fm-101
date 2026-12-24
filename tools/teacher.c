/* SPDX-License-Identifier: MPL-2.0 */
/* The live teacher by itself, for the page of controls: the firmware's own fm_coach.c, fm_gen.c and glo_words.h, so that every control
 * there says what the FM-1 says about it, at its value and in its wiring. Made into web/control/teacher.wasm by
 * tools/make_teacher.sh; tests/teacher_check.mjs holds it against the firmware's own answers. */
#include "fm_coach.h"
#include "fm_gen.h"
#include "glo_words.h"
#define OUT(name) __attribute__((visibility("default"), export_name(#name))) name
static patch_t pt;
static uint8_t gp[GEN_NP];
static char words[FM_COACH_MAX + 1u];
void OUT(t_patch)(uint32_t i, int32_t v) { if (i < P_N) fm_param_set(&pt, i, v); }
void OUT(t_gen)(uint32_t i, int32_t v) { if (i < GEN_NP) gp[i] = (uint8_t)v; }
const char *OUT(t_patch_words)(uint32_t i) { words[0] = 0; if (i < P_N) fm_coach(&pt, i, words); return words; }
const char *OUT(t_set_words)(uint32_t i) { return i < sizeof GLO_HELP / sizeof GLO_HELP[0] ? GLO_HELP[i] : ""; }
const char *OUT(t_gen_words)(uint32_t i) { words[0] = 0; if (i < GEN_NP) gen_coach(gp, i, words); return words; }
