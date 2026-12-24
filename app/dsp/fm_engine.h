/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the engine. Portable C99, float, no allocation, no platform headers.
 *
 * ONE BLOCK (128 frames, 2.9 ms), BOTH CORES
 *   core 0  fm_begin       the queued notes, then four control steps for every voice: pitch, envelopes, LFO. Deals the
 *                          sounding voices out like cards, so each core has half of them
 *   both    fm_voices(k)   k = 0 here, k = 1 on core 1: its own voices into its own buffer
 *   core 0  fm_mix         the two buffers summed, chorus, delay
 *   both    fm_reverb(k)   k = 0 the left side, k = 1 the right: the two halves share no memory
 *   core 0  fm_end         levels, the limiter, the scope's tap, how long it has been silent
 * The parts that run at once write to different memory, so the sound is the same bit for bit on one core or two.
 * No block of delay is added.
 *
 * The main loop talks to it through fm_post_* (a queue) and single bytes of fm_t.patch. */
#pragma once
#include <stdint.h>
#include "fm_patch.h"

#define FM_VOICES 8u
#define FM_BLOCK 128u
#define FM_STEP 32u                      /* a control step: 0.73 ms */
#define FM_STEPS (FM_BLOCK / FM_STEP)
#define FM_TAB_LOG2 9u
#define FM_TAB (1u << FM_TAB_LOG2)
#define FM_MIPS 8u                       /* table m holds harmonics 1 .. 128 >> m */
#define FM_DLY_LEN 15456u                /* 350 ms */
#define FM_RV_SIDE 6144u                 /* one side's combs and all-passes */
#define FM_CH_LEN 1024u
#define FM_QLEN 64u
#define FM_TAP 2048u
#define FM_FLOOR 0.00006f                /* -84 dBFS: under this it is silence */

typedef struct {                         /* the big memory: the app places it */
    float sine[FM_TAB + 1u];
    float wave[FM_WAVES - 1u][FM_MIPS][FM_TAB + 1u];
    int16_t dl[FM_DLY_LEN], dr[FM_DLY_LEN];
    int16_t rv[2][FM_RV_SIDE];
    float ch[FM_CH_LEN];
} fm_mem_t;

enum { ENV_IDLE, ENV_ATTACK, ENV_DECAY, ENV_RELEASE };
typedef struct {
    int8_t note;                         /* -1 free */
    uint8_t gate, vel, fade;             /* fade: taken for another note, or shed: 1 going out over this block, 2 out */
    int8_t next_note;                    /* the note that takes it after the fade, -1 none */
    uint8_t next_vel;
    uint8_t stage[FM_OPS];
    uint32_t age;
    float pitch, target;                 /* MIDI notes */
    float env[FM_OPS];
    uint32_t ph[FM_OPS];
    float amp[FM_OPS], fb;               /* as last ramped to: a carrier's gain, a modulator's index in turns */
    float z1, z2;                        /* operator 3's last two samples */
    /* what fm_begin works out for fm_voices */
    uint32_t inc[FM_STEPS][FM_OPS];
    float to[FM_STEPS][FM_OPS], fbto[FM_STEPS];
    const float *tab[FM_OPS];
} fm_voice_t;

typedef struct {
    uint32_t len[6], pos[6], base[6];    /* four combs, two all-passes */
    float filt[4];
    float out[FM_BLOCK];
} fm_side_t;

typedef struct {
    fm_mem_t *mem;
    float sr;
    patch_t patch, pending;              /* patch: what plays; single bytes edited live */
    volatile uint8_t pending_set, shed, panic, hush;
    uint8_t algo;                        /* the wiring this block: read once, so both cores agree */
    uint8_t algo_fade, hushing;
    fm_voice_t v[FM_VOICES];
    uint8_t deal[2][FM_VOICES], ndeal[2];
    float bus[2][FM_BLOCK];
    uint8_t q_note[FM_QLEN], q_vel[FM_QLEN];
    volatile uint32_t q_w, q_r, hush_q;  /* hush_q: notes from here on were played after the hush, and are kept */
    int8_t stack[16];
    uint8_t stack_vel[16];
    uint32_t nstack, clock, rng;
    float last_pitch, lfo_ph, lfo_sh, lfo_val;
    float tune;                          /* semitones */
    uint8_t comfort;
    float cf_l, cf_r;
    /* effects */
    float l[FM_BLOCK], r[FM_BLOCK];
    uint32_t dly_w, ch_w;
    float dly_t, damp_l, damp_r, ch_ph;
    uint8_t dly_stale, rv_stale, rv_on;
    fm_side_t side[2];
    /* what the screen and the saver read */
    float tap[FM_TAP], peak, glow[FM_OPS];
    volatile uint32_t tap_w, silent;     /* frames since anything was heard, notes and echoes both */
} fm_t;

void fm_init(fm_t *e, fm_mem_t *m, float sr);
void fm_post_patch(fm_t *e, const patch_t *p);
void fm_post_note(fm_t *e, int32_t note, int32_t vel);      /* main loop; vel 0 lets go */
void fm_note_on(fm_t *e, int32_t note, int32_t vel);        /* the audio interrupt only, as the two below */
void fm_note_off(fm_t *e, int32_t note);
void fm_all_off(fm_t *e);
void fm_panic(fm_t *e);
void fm_hush(fm_t *e);                                      /* everything out, echoes too, over one block: no click */

void fm_begin(fm_t *e);
void fm_voices(fm_t *e, uint32_t k);
int fm_mix(fm_t *e);                                        /* 1: there is a reverb to run */
void fm_reverb(fm_t *e, uint32_t k);
void fm_end(fm_t *e);                                       /* the block is in e->l, e->r, within +-1 */
void fm_block(fm_t *e);                                     /* all of it on one core */

uint32_t fm_active(const fm_t *e);
/* 1: nothing sounds, no note is waiting, and nothing has for longer than the longest echo, so the flash may be written */
int fm_quiet(const fm_t *e);
/* the index guard: how much of its indices a voice may use before its sidebands pass the top of the range */
float fm_guard(uint32_t algo, float sr, const float hz[FM_OPS], const float idx[FM_OPS]);
