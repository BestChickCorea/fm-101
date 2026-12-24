/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the rhythm generator, four ways for the synth to play by itself, so both hands are free for the knobs.
 *   Arp      the chord's notes, one after another          Chords   a progression, in the key you press
 *   Euclid   hits spread as evenly as they go              Turing   a melody that loops, and slowly changes
 * It only starts and ends notes. Its clock counts the samples rendered, in the audio interrupt: a step begins with the
 * block it falls in, and what is left over is carried, so the tempo never drifts. The main loop hands it a chord and its
 * settings. Portable C99. (From Subtract 101's app/gen.h. Here a chord stays after the keys are let go, until the next.) */
#pragma once
#include <stdint.h>
#include "fm_engine.h"

enum { GEN_ARP, GEN_CHORDS, GEN_EUCLID, GEN_TURING, GEN_MODES };
/* its settings, a byte each */
enum {
    GEN_MODE, GEN_TEMPO,
    GA_PAT, GA_RATE, GA_OCT, GA_GATE,
    GC_PROG, GC_VOICE, GC_RHY, GC_KEY,
    GE_STEPS, GE_HITS, GE_ROT, GE_RATE,
    GT_LEN, GT_CHANGE, GT_RANGE, GT_RATE,
    GEN_NP
};
#define GEN_HOLD 8u                      /* a chord's notes at most */
#define GEN_LIST 32u

typedef struct {
    volatile uint8_t run;
    volatile uint8_t held[GEN_HOLD], nheld, root;        /* the chord, in the order played; the last key */
    int32_t due;                         /* to the next step, in 256ths of a sample: what is left over is carried */
    uint32_t step, clock, rng;
    uint16_t reg;                        /* Turing's loop, a bit a step */
    uint8_t on[FM_VOICES], non, last;    /* its notes sounding; the last it began */
    uint32_t off_at[FM_VOICES];
    volatile uint32_t notes;             /* begun since the start: for the pictures and the tests */
} gen_t;

typedef struct { const char *name; uint8_t lo, hi, def; } gen_param_t;
const gen_param_t *gen_param(uint32_t k);
void gen_defaults(uint8_t *p);
int gen_valid(const uint8_t *p);
void gen_text(uint32_t k, int32_t v, char *out);                     /* at most 11 characters */
void gen_coach(const uint8_t *p, uint32_t k, char out[113]);         /* what this value does to what you hear */

/* the main loop */
void gen_chord(gen_t *g, int32_t note, int first);                   /* a key: first, it begins a new chord */
void gen_start(gen_t *g);
/* the audio interrupt, before each block */
void gen_audio(gen_t *g, fm_t *e, const uint8_t *p, uint32_t frames);

/* for the pictures and the tests */
uint32_t gen_arp_list(const gen_t *g, const uint8_t *p, uint8_t out[GEN_LIST]);     /* a cycle's notes, in order */
int gen_euclid_hit(uint32_t i, uint32_t steps, uint32_t hits, uint32_t rot);
uint32_t gen_prog_len(const uint8_t *p);
void gen_chord_name(const uint8_t *p, uint32_t c, char out[8]);
uint32_t gen_chord_notes(const uint8_t *p, uint32_t c, uint8_t out[4]);
int gen_rhythm_hit(const uint8_t *p, uint32_t eighth);
int32_t gen_turing_note(const gen_t *g, const uint8_t *p, uint16_t reg);
