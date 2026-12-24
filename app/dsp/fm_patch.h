/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the patch, 96 bytes, and the parameter table that the screen, the lessons, MIDI and the tests all read.
 * Portable C99: no platform headers, no double, no allocation. The format: docs/FM_101_BUILD.md section 5. */
#pragma once
#include <stdint.h>

#define PATCH_MAGIC 0x31304D46u          /* "FM01" */
#define PATCH_VERSION 1u
#define PATCH_NAME_LEN 12u
#define PATCH_SIZE 96u
#define FM_OPS 3u
#define FM_ALGOS 5u
#define FM_NFACTORY 48u                  /* 48 for 1.0; may grow to 64 */
#define FM_NRATIOS 48u

enum { WAVE_SINE, WAVE_HALF, WAVE_ABS, WAVE_ODD, FM_WAVES };
enum { LFO_SINE, LFO_TRI, LFO_SQR, LFO_SH, LFO_NWAVES };
enum { DEST_PITCH, DEST_INDEX, DEST_LEVEL, LFO_NDESTS };
enum { CAT_INIT, CAT_KEYS, CAT_BASS, CAT_BELL, CAT_LEAD, CAT_PAD, CAT_DRUM, CAT_N };

typedef struct __attribute__((packed)) {
    uint8_t ratio;                       /* fm_ratio_at(0 .. 47): x0.50 .. x16.00 */
    uint8_t fixed;                       /* 1: the pitch is fixed_hz's, whatever the key */
    uint8_t fixed_hz;                    /* 20 * 200^(v/127) Hz */
    int8_t fine;                         /* -50 .. +50 cents */
    uint8_t level;                       /* a carrier's level, or a modulator's index: 8 * (v/127)^2 */
    uint8_t vel;                         /* how far velocity opens the level */
    uint8_t wave;                        /* WAVE_* */
    uint8_t a, d, s, r;
    uint8_t rsv;
} fm_op_t;                               /* 12 bytes */

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t version, category;
    char name[PATCH_NAME_LEN];           /* at most 11 characters, null-padded */
    uint8_t algo;                        /* 0 .. 4 */
    uint8_t feedback;                    /* operator 3 into itself */
    fm_op_t op[FM_OPS];
    uint8_t lfo_wave, lfo_dest, lfo_rate, lfo_depth;
    uint8_t mono, glide;
    uint8_t delay_time, delay_mix, reverb_size, reverb_mix, chorus, gain;   /* gain: (v - 100) / 2 dB */
    uint8_t brightness;                  /* every modulator's index: 64 as set, 0 none, 127 double */
    uint8_t mod_decay;                   /* every modulator's decay and release: 64 as set, 0 a quarter, 127 four times */
    uint8_t rsv[24];
    uint16_t crc16;                      /* CRC-16/CCITT-FALSE over the 94 bytes before it */
} patch_t;
typedef char fm_op_size_check[sizeof(fm_op_t) == 12u ? 1 : -1];
typedef char patch_size_check[sizeof(patch_t) == PATCH_SIZE ? 1 : -1];

/* ---- parameters ---- one number each. An operator's are P_OP(o, OP_*) */
enum { OP_RATIO, OP_FIXED, OP_HZ, OP_FINE, OP_LEVEL, OP_VEL, OP_WAVE, OP_A, OP_D, OP_S, OP_R, OP_N };
#define P_OP(o, k) ((uint32_t)(o) * OP_N + (uint32_t)(k))
enum { P_ALGO = 3 * OP_N, P_FEEDBACK, P_LFO_WAVE, P_LFO_DEST, P_LFO_RATE, P_LFO_DEPTH, P_MONO, P_GLIDE, P_DLY_TIME,
       P_DLY_MIX, P_REV_SIZE, P_REV_MIX, P_CHORUS, P_GAIN, P_BRIGHT, P_MOD_DECAY, P_N };
typedef char fm_param_mask_check[P_N <= 64 ? 1 : -1];   /* a lesson's allow mask is one uint64_t of parameters alone */

typedef struct { const char *name, *help; int16_t min, max; } fm_param_t;
const fm_param_t *fm_param(uint32_t id);
int32_t fm_param_get(const patch_t *p, uint32_t id);
void fm_param_set(patch_t *p, uint32_t id, int32_t v);              /* clamped */
void fm_param_text(const patch_t *p, uint32_t id, char *out);       /* at most 11 characters: "x3.50", "2.4", "650 ms" */

int fm_is_carrier(uint32_t algo, uint32_t op);
const char *fm_algo_name(uint32_t algo);
const char *fm_category_name(uint32_t c);
float fm_ratio_at(uint32_t i);
float fm_fixed_hz(float v);
float fm_index_at(float v);              /* radians, 0 .. 8 */
float fm_env_ms(float v);                /* 1 ms .. 6 s */
float fm_lfo_hz(float v);
float fm_delay_ms(float v);
float fm_glide_ms(float v);

void fm_patch_init(patch_t *p);          /* one sine */
void fm_patch_seal(patch_t *p);
int fm_patch_valid(const patch_t *p);    /* magic, version, CRC, and every parameter in its range */
void fm_patch_factory(uint32_t i, patch_t *out);
