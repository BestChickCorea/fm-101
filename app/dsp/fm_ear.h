/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the Ear Trainer's judgement, apart from the panel: deals a round, scores an answer, says how the two differ.
 *
 * THE SCORE follows what is heard, not which knob made it:
 *   - an index is the operator's LEVEL times BRIGHTNESS, a modulator's times are its own times MOD DECAY's
 *   - operators that could trade places in this wiring may (the harmonic on OP 2 or on OP 3 is the same organ)
 *   - what can't be heard is left out: a silent operator's settings, an LFO at depth 0, velocity, the output level
 *   - a change to something the round didn't touch counts against it */
#pragma once
#include "fm_patch.h"
#define FM_EAR_TIERS 3u
#define FM_EAR_PASS 85u
#define FM_EAR_KINDS 16u                 /* 0..9 one thing, 10..15 two or three */
#define FM_EAR_TEXT 112u

typedef struct {
    patch_t start, target;
    uint64_t mask;                       /* the parameters the round varied */
    uint8_t tier, kind, factory;         /* factory: tier 3's F number - 1 */
} fm_round_t;

void fm_ear_deal(fm_round_t *r, uint32_t tier, uint32_t *rng);
void fm_ear_make(fm_round_t *r, uint32_t kind, uint32_t *rng);       /* one kind of round (the tests) */
uint32_t fm_ear_score(const patch_t *me, const fm_round_t *r);       /* 0 .. 100 */
/* the parameter furthest off (in the target's numbering), or -1 */
int32_t fm_ear_worst(const patch_t *me, const fm_round_t *r);
/* yours, its operators in the order that fits the target best */
void fm_ear_align(const patch_t *me, const fm_round_t *r, patch_t *out);
/* how the target differs from yours, in what you hear: never the answer itself */
void fm_ear_hint(const patch_t *me, const fm_round_t *r, char out[FM_EAR_TEXT + 1u]);
const char *fm_ear_clue(const fm_round_t *r);                        /* what to listen for, before the first try */
