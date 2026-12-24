/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the patch format, the parameter table and the factory sounds. */
#include "fm_patch.h"
#include "fastmath.h"

/* the ratios worth a stop: whole and half numbers, and the ones that make bells (1.41, 2.76, 3.73, 5.40, 8.93, 13.34) */
static const uint16_t RATIO[FM_NRATIOS] = {
    50, 71, 75, 100, 125, 133, 141, 150, 167, 175, 200, 225, 250, 276, 283, 300, 325, 350, 373, 400, 424, 450, 500, 540,
    550, 600, 650, 700, 707, 750, 800, 850, 893, 900, 950, 1000, 1050, 1100, 1150, 1200, 1250, 1300, 1334, 1400, 1450,
    1500, 1550, 1600};
float fm_ratio_at(uint32_t i) { return (float)RATIO[i < FM_NRATIOS ? i : FM_NRATIOS - 1u] * 0.01f; }

float fm_fixed_hz(float v) { return 20.0f * fm_exp2f(v * (7.6438562f / 127.0f)); }
float fm_index_at(float v) { v *= 1.0f / 127.0f; return 8.0f * v * v; }
float fm_env_ms(float v) { v *= 1.0f / 127.0f; return 1.0f + 5999.0f * v * v * v; }
float fm_lfo_hz(float v) { return 0.1f * fm_exp2f(v * (7.6438562f / 127.0f)); }
float fm_delay_ms(float v) { return 40.0f + v * (310.0f / 127.0f); }
float fm_glide_ms(float v) { v *= 1.0f / 127.0f; return 500.0f * v * v * v; }

/* bit o: operator o + 1 is heard */
static const uint8_t CARRIERS[FM_ALGOS] = {7u, 5u, 1u, 3u, 1u};
int fm_is_carrier(uint32_t algo, uint32_t op) { return CARRIERS[algo < FM_ALGOS ? algo : 0u] >> op & 1u; }
const char *fm_algo_name(uint32_t a)
{
    static const char *const N[FM_ALGOS] = {"ADD", "PAIR+1", "Y-SUM", "SPLIT", "STACK"};
    return N[a < FM_ALGOS ? a : 0u];
}
const char *fm_category_name(uint32_t c)
{
    static const char *const N[CAT_N] = {"INIT", "KEYS", "BASS", "BELL", "LEAD", "PAD", "DRUM"};
    return N[c < CAT_N ? c : 0u];
}

/* ------------------------------------------------------------- parameters --- */
static const fm_param_t OPP[OP_N] = {
    {"RATIO", "The operator's pitch as a multiple of the key's. Whole numbers stay in tune, others ring like bells.", 0, FM_NRATIOS - 1},
    {"PITCH", "RATIO follows the keys. FIXED stays at one frequency: thumps, clicks and drums.", 0, 1},
    {"FIXED HZ", "The one frequency this operator plays, whatever the key.", 0, 127},
    {"FINE", "A small detune, in hundredths of a semitone. Two operators slightly apart beat slowly.", -50, 50},
    {"LEVEL", "A carrier: how loud it is. A modulator: its index, how many harmonics it adds.", 0, 127},
    {"VELOCITY", "How much a harder key opens this operator. On a modulator, harder is brighter.", 0, 127},
    {"WAVE", "The operator's own shape. A sine is the pure FM sound, the others start with harmonics.", 0, FM_WAVES - 1},
    {"ATTACK", "How long this operator takes to reach full level.", 0, 127},
    {"DECAY", "How long it then takes to fall to the sustain level.", 0, 127},
    {"SUSTAIN", "The level it holds while the key is down.", 0, 127},
    {"RELEASE", "How long it takes to fade after you let go.", 0, 127}};
static const fm_param_t REST[P_N - P_ALGO] = {
    {"ALGORITHM", "How the three operators are wired: which are heard and which change the others.", 0, FM_ALGOS - 1},
    {"FEEDBACK", "Operator 3 into itself: from a sine to a saw, then to noise.", 0, 127},
    {"LFO WAVE", "The shape of the slow movement.", 0, LFO_NWAVES - 1},
    {"LFO TO", "What moves: the pitch (vibrato), the index (a wah), or the level (tremolo).", 0, LFO_NDESTS - 1},
    {"LFO RATE", "How fast it moves.", 0, 127},
    {"LFO DEPTH", "How far it moves.", 0, 127},
    {"VOICES", "POLY plays chords. MONO plays one note, the last one.", 0, 1},
    {"GLIDE", "How long the pitch slides from one note to the next.", 0, 127},
    {"DLY TIME", "The time between echoes.", 0, 127},
    {"DELAY", "How loud the echoes are, and how many.", 0, 127},
    {"REV SIZE", "From a small room to a hall.", 0, 127},
    {"REVERB", "How much of the room you hear.", 0, 127},
    {"CHORUS", "A second, slowly moving copy: wider and softer.", 0, 2},
    {"OUTPUT", "The patch's overall level.", 40, 127},
    {"BRIGHTNESS", "Every modulator's index at once: the sound's brightness.", 0, 127},
    {"MOD DECAY", "Every modulator's decay at once: how fast the brightness fades.", 0, 127}};
const fm_param_t *fm_param(uint32_t id)
{
    return id < P_ALGO ? &OPP[id % OP_N] : &REST[(id < P_N ? id : P_GAIN) - P_ALGO];
}

static uint8_t *field(patch_t *p, uint32_t id)
{
    if (id < P_ALGO) {
        fm_op_t *o = &p->op[id / OP_N];
        switch (id % OP_N) {
        case OP_RATIO: return &o->ratio;
        case OP_FIXED: return &o->fixed;
        case OP_HZ: return &o->fixed_hz;
        case OP_FINE: return (uint8_t *)&o->fine;
        case OP_LEVEL: return &o->level;
        case OP_VEL: return &o->vel;
        case OP_WAVE: return &o->wave;
        case OP_A: return &o->a;
        case OP_D: return &o->d;
        case OP_S: return &o->s;
        default: return &o->r;
        }
    }
    switch (id) {
    case P_ALGO: return &p->algo;
    case P_FEEDBACK: return &p->feedback;
    case P_LFO_WAVE: return &p->lfo_wave;
    case P_LFO_DEST: return &p->lfo_dest;
    case P_LFO_RATE: return &p->lfo_rate;
    case P_LFO_DEPTH: return &p->lfo_depth;
    case P_MONO: return &p->mono;
    case P_GLIDE: return &p->glide;
    case P_DLY_TIME: return &p->delay_time;
    case P_DLY_MIX: return &p->delay_mix;
    case P_REV_SIZE: return &p->reverb_size;
    case P_REV_MIX: return &p->reverb_mix;
    case P_CHORUS: return &p->chorus;
    case P_BRIGHT: return &p->brightness;
    case P_MOD_DECAY: return &p->mod_decay;
    default: return &p->gain;
    }
}
int32_t fm_param_get(const patch_t *p, uint32_t id)
{
    uint8_t v = *field((patch_t *)(uintptr_t)p, id);
    return id < P_ALGO && id % OP_N == OP_FINE ? (int32_t)(int8_t)v : (int32_t)v;
}
void fm_param_set(patch_t *p, uint32_t id, int32_t v)
{
    const fm_param_t *q = fm_param(id);
    v = v < q->min ? q->min : v > q->max ? q->max : v;
    *field(p, id) = (uint8_t)v;
}

/* ---- text ---- */
static char *puts_(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *putu(char *d, uint32_t v)
{
    char t[10];
    uint32_t n = 0;
    do t[n++] = (char)('0' + v % 10u); while (v /= 10u);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}
static char *putfix(char *d, uint32_t v, uint32_t places)    /* v / 10^places */
{
    uint32_t k = places == 2u ? 100u : 10u;
    d = puts_(putu(d, v / k), ".");
    if (places == 2u)
        *d++ = (char)('0' + v / 10u % 10u);
    *d++ = (char)('0' + v % 10u);
    *d = 0;
    return d;
}
static void ms_text(char *d, float ms)
{
    if (ms < 1000.0f)
        puts_(putu(d, (uint32_t)(ms + 0.5f)), " ms");
    else
        puts_(putfix(d, (uint32_t)(ms * 0.01f + 0.5f), 1u), " s");
}
static uint32_t pct(int32_t v) { return ((uint32_t)v * 100u + 63u) / 127u; }

void fm_param_text(const patch_t *p, uint32_t id, char *d)
{
    static const char *const WV[FM_WAVES] = {"SINE", "HALF", "ABS", "ODD"}, *const LW[LFO_NWAVES] = {"SINE", "TRI", "SQUARE", "S&H"},
                      *const LD[LFO_NDESTS] = {"PITCH", "INDEX", "LEVEL"}, *const CH[3] = {"OFF", "I", "II"};
    int32_t v = fm_param_get(p, id);
    *d = 0;
    if (id < P_ALGO) {
        switch (id % OP_N) {
        case OP_RATIO: *d++ = 'x'; putfix(d, RATIO[v], 2u); return;
        case OP_FIXED: puts_(d, v ? "FIXED" : "RATIO"); return;
        case OP_HZ: puts_(putu(d, (uint32_t)(fm_fixed_hz((float)v) + 0.5f)), " Hz"); return;
        case OP_FINE: if (v) *d++ = v < 0 ? '-' : '+'; puts_(putu(d, (uint32_t)(v < 0 ? -v : v)), " ct"); return;
        case OP_LEVEL:
            if (fm_is_carrier(p->algo, id / OP_N))
                puts_(putu(d, pct(v)), "%");
            else
                putfix(d, (uint32_t)(fm_index_at((float)v) * 100.0f + 0.5f), 2u);
            return;
        case OP_WAVE: puts_(d, WV[v]); return;
        case OP_A: case OP_D: case OP_R: ms_text(d, fm_env_ms((float)v)); return;
        default: puts_(putu(d, pct(v)), "%"); return;
        }
    }
    switch (id) {
    case P_ALGO: *d++ = (char)('1' + v); *d++ = ' '; puts_(d, fm_algo_name((uint32_t)v)); return;
    case P_LFO_WAVE: puts_(d, LW[v]); return;
    case P_LFO_DEST: puts_(d, LD[v]); return;
    case P_LFO_RATE: puts_(putfix(d, (uint32_t)(fm_lfo_hz((float)v) * 10.0f + 0.5f), 1u), " Hz"); return;
    case P_MONO: puts_(d, v ? "MONO" : "POLY"); return;
    case P_GLIDE: ms_text(d, fm_glide_ms((float)v)); return;
    case P_DLY_TIME: ms_text(d, fm_delay_ms((float)v)); return;
    case P_CHORUS: puts_(d, CH[v]); return;
    case P_GAIN: v -= 100; if (v) *d++ = v < 0 ? '-' : '+'; puts_(putfix(d, (uint32_t)(v < 0 ? -v : v) * 5u, 1u), " dB"); return;
    case P_BRIGHT: puts_(putu(d, (uint32_t)v * 100u / 64u), "%"); return;
    case P_MOD_DECAY: *d++ = 'x'; putfix(d, (uint32_t)(fm_exp2f((float)(v - 64) * (1.0f / 32.0f)) * 100.0f + 0.5f), 2u); return;
    default: puts_(putu(d, pct(v)), "%"); return;
    }
}

/* -------------------------------------------------------------- integrity --- */
static uint16_t crc16(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFu, k;
    while (n--)
        for (c ^= (uint32_t)*p++ << 8, k = 0; k < 8u; k++)
            c = c & 0x8000u ? (c << 1 ^ 0x1021u) & 0xFFFFu : c << 1 & 0xFFFFu;
    return (uint16_t)c;
}
void fm_patch_seal(patch_t *p)
{
    p->magic = PATCH_MAGIC;
    p->version = PATCH_VERSION;
    p->name[PATCH_NAME_LEN - 1u] = 0;
    p->crc16 = crc16((const uint8_t *)p, PATCH_SIZE - 2u);
}
int fm_patch_valid(const patch_t *p)
{
    uint32_t i;
    if (p->magic != PATCH_MAGIC || p->version != PATCH_VERSION || p->category >= CAT_N || p->name[PATCH_NAME_LEN - 1u]
        || p->crc16 != crc16((const uint8_t *)p, PATCH_SIZE - 2u))
        return 0;
    for (i = 0; i < P_N; i++) {
        int32_t v = fm_param_get(p, i);
        if (v < fm_param(i)->min || v > fm_param(i)->max)
            return 0;
    }
    return 1;
}

/* ---------------------------------------------------------- factory sounds --- */
/* ratios by their place in RATIO */
enum { R050 = 0, R100 = 3, R141 = 6, R200 = 10, R276 = 13, R300 = 15, R350 = 17, R400 = 19, R500 = 22, R540 = 23, R700 = 27,
       R893 = 32, R1400 = 43,
       R150 = 7, R424 = 20, R600 = 25, R650 = 26, R1000 = 35, R071 = 1, R1600 = 47 };
#define O(ra, fi, lv, ve, wv, a, d, s, r) {ra, 0, 40, fi, lv, ve, wv, a, d, s, r, 0}
#define HZ(h, lv, ve, wv, a, d, s, r) {R100, 1, h, 0, lv, ve, wv, a, d, s, r, 0}
typedef struct {
    char name[PATCH_NAME_LEN];
    uint8_t cat, algo, fb;
    fm_op_t op[3];
    uint8_t lfo[4], mono, glide, fx[5], gain;        /* fx: delay time, delay, reverb size, reverb, chorus */
} row_t;
static const row_t BANK[FM_NFACTORY] = {
    {"INIT SINE", CAT_INIT, 0, 0, {O(R100, 0, 127, 0, 0, 0, 40, 127, 25), O(R200, 0, 0, 0, 0, 0, 40, 127, 25), O(R300, 0, 0, 0, 0, 0, 40, 127, 25)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 50, 0, 0}, 99},
    {"GLASS EP", CAT_KEYS, 1, 0, {O(R100, 0, 118, 90, 0, 0, 86, 0, 40), O(R1400, 0, 66, 127, 0, 0, 58, 0, 36), O(R100, 5, 92, 80, 0, 0, 92, 0, 44)},
     {0, 2, 84, 0}, 0, 0, {64, 0, 60, 40, 1}, 92},
    {"WARM TINES", CAT_KEYS, 1, 0, {O(R100, 0, 118, 60, 0, 0, 88, 0, 42), O(R100, 0, 60, 110, 0, 0, 78, 20, 42), O(R200, -4, 52, 30, 0, 0, 70, 0, 40)},
     {0, 2, 86, 18}, 0, 0, {64, 0, 56, 36, 1}, 102},
    {"DRAWBARS", CAT_KEYS, 0, 0, {O(R050, 0, 100, 0, 0, 2, 40, 127, 18), O(R100, 0, 106, 0, 0, 2, 40, 127, 18), O(R300, 0, 74, 0, 0, 0, 52, 70, 16)},
     {0, 0, 98, 6}, 0, 0, {64, 0, 60, 34, 2}, 98},
    {"SOLID BASS", CAT_BASS, 1, 0, {O(R100, 0, 122, 30, 0, 0, 80, 60, 24), O(R100, 0, 84, 90, 0, 0, 62, 26, 24), O(R050, 0, 84, 0, 0, 0, 80, 90, 24)},
     {0, 0, 80, 0}, 1, 40, {64, 0, 40, 0, 0}, 106},
    {"RUBBER BASS", CAT_BASS, 4, 20, {O(R100, 0, 124, 30, 0, 0, 84, 40, 26), O(R050, 0, 76, 80, 0, 0, 66, 20, 26), O(R200, 0, 62, 60, 0, 0, 48, 0, 26)},
     {0, 0, 80, 0}, 1, 50, {64, 0, 40, 10, 0}, 101},
    {"TUBE BELL", CAT_BELL, 1, 0, {O(R100, 0, 110, 40, 0, 0, 112, 0, 108), O(R350, 0, 72, 60, 0, 0, 104, 0, 104), O(R100, 6, 70, 20, 0, 0, 108, 0, 104)},
     {0, 0, 80, 0}, 0, 0, {80, 24, 100, 60, 0}, 99},
    {"TEMPLE", CAT_BELL, 2, 0, {O(R100, 0, 120, 40, 0, 0, 118, 0, 112), O(R141, 0, 66, 50, 0, 0, 108, 0, 108), O(R276, 0, 56, 70, 0, 0, 90, 0, 90)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 116, 66, 0}, 94},
    {"MARIMBA", CAT_BELL, 1, 0, {O(R100, 0, 122, 50, 0, 0, 66, 0, 60), O(R400, 0, 50, 90, 0, 0, 34, 0, 34), O(R893, 0, 44, 90, 0, 0, 34, 0, 34)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 48, 34, 0}, 102},
    {"BRASS STACK", CAT_LEAD, 4, 34, {O(R100, 0, 118, 30, 0, 26, 60, 110, 34), O(R100, 3, 66, 70, 0, 38, 70, 88, 34), O(R100, -3, 44, 40, 0, 32, 60, 80, 34)},
     {0, 0, 90, 5}, 0, 0, {64, 0, 70, 38, 1}, 91},
    {"SAW LEAD", CAT_LEAD, 0, 78, {O(R100, -6, 40, 0, WAVE_ODD, 2, 50, 110, 30), O(R200, 0, 40, 0, 0, 2, 50, 100, 30), O(R100, 5, 116, 0, 0, 2, 50, 120, 30)},
     {0, 0, 92, 8}, 1, 60, {90, 40, 60, 24, 0}, 110},
    {"FORMANTS", CAT_LEAD, 3, 24, {O(R100, -4, 108, 0, 0, 10, 60, 120, 40), O(R500, 4, 70, 20, 0, 14, 64, 90, 40), O(R100, 0, 66, 40, 0, 20, 70, 90, 40)},
     {1, 1, 74, 26}, 0, 0, {64, 20, 70, 36, 1}, 98},
    {"SLOW GLASS", CAT_PAD, 3, 0, {O(R100, -5, 110, 0, 0, 72, 70, 118, 88), O(R200, 6, 84, 0, 0, 78, 70, 100, 88), O(R300, 0, 48, 0, 0, 92, 96, 50, 88)},
     {0, 1, 24, 40}, 0, 0, {100, 26, 110, 66, 2}, 91},
    {"DEEP CHOIR", CAT_PAD, 2, 0, {O(R100, 0, 116, 0, WAVE_HALF, 66, 60, 120, 84), O(R100, 7, 44, 0, 0, 70, 70, 100, 84), O(R200, -7, 36, 0, 0, 84, 90, 70, 84)},
     {0, 0, 84, 5}, 0, 0, {64, 0, 110, 60, 2}, 94},
    {"FM KICK", CAT_DRUM, 4, 0, {HZ(24, 127, 30, 0, 0, 58, 0, 50), HZ(20, 100, 40, 0, 0, 30, 0, 30), HZ(60, 50, 60, 0, 0, 16, 0, 16)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 30, 0, 0}, 96},
    {"STEEL HIT", CAT_DRUM, 4, 96, {O(R141, 0, 116, 50, 0, 0, 62, 0, 60), O(R540, 0, 90, 70, 0, 0, 58, 0, 58), O(R700, 0, 84, 70, 0, 0, 40, 0, 40)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 44, 30, 0}, 99},
    /* ---- F17: keys ---- */
    {"NIGHT KEYS", CAT_KEYS, 2, 0, {O(R100, 0, 118, 60, 0, 0, 98, 0, 46), O(R100, 0, 78, 120, 0, 0, 76, 30, 46), O(R700, 0, 46, 127, 0, 0, 60, 0, 40)},
     {0, 2, 74, 40}, 0, 0, {64, 0, 60, 42, 1}, 95},
    {"REED PIANO", CAT_KEYS, 1, 0, {O(R100, 0, 118, 50, 0, 0, 84, 30, 30), O(R200, 0, 66, 110, 0, 0, 72, 30, 30), O(R300, 3, 52, 60, 0, 0, 62, 0, 24)},
     {0, 2, 90, 44}, 0, 0, {64, 0, 50, 26, 0}, 98},
    {"CLAV BITE", CAT_KEYS, 4, 30, {O(R100, 0, 122, 30, 0, 0, 74, 20, 10), O(R300, 0, 78, 90, 0, 0, 62, 20, 10), O(R100, 0, 62, 70, 0, 0, 46, 0, 10)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 36, 14, 0}, 94},
    {"TOY PIANO", CAT_KEYS, 1, 0, {O(R100, 0, 116, 50, 0, 0, 74, 0, 46), O(R540, 0, 52, 90, 0, 0, 40, 0, 40), O(R424, 0, 64, 40, 0, 0, 58, 0, 40)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 44, 30, 0}, 102},
    {"HARPSICHORD", CAT_KEYS, 2, 60, {O(R100, 0, 120, 0, WAVE_HALF, 0, 90, 0, 16), O(R300, 0, 74, 0, 0, 0, 86, 20, 16), O(R700, 0, 52, 0, 0, 0, 70, 0, 16)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 56, 30, 0}, 96},
    {"JAZZ ORGAN", CAT_KEYS, 0, 0, {O(R100, 0, 106, 0, 0, 1, 40, 127, 12), O(R150, 0, 94, 0, 0, 1, 40, 127, 12), O(R400, 0, 90, 0, 0, 0, 46, 0, 10)},
     {0, 0, 97, 12}, 0, 0, {64, 0, 50, 22, 2}, 95},
    {"CHAPEL", CAT_KEYS, 3, 0, {O(R100, -2, 106, 0, 0, 16, 40, 127, 42), O(R400, 3, 84, 0, 0, 12, 40, 127, 42), O(R200, 0, 52, 0, 0, 22, 60, 100, 42)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 118, 84, 0}, 93},
    {"SOFT GRAND", CAT_KEYS, 2, 0, {O(R100, 0, 120, 70, 0, 0, 102, 0, 38), O(R100, 0, 62, 90, 0, 0, 84, 0, 38), O(R300, 0, 42, 110, 0, 0, 52, 0, 30)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 54, 30, 0}, 97},
    /* ---- F25: basses, each a lesson at work: the index, brightness in time, feedback, the stack ---- */
    {"GROWL BASS", CAT_BASS, 1, 0, {O(R100, 0, 118, 20, 0, 2, 60, 120, 22), O(R200, 0, 92, 60, 0, 22, 70, 104, 22), O(R050, 0, 96, 0, 0, 2, 60, 120, 22)},
     {1, 1, 88, 84}, 1, 46, {64, 0, 40, 0, 0}, 102},
    {"SLAP BASS", CAT_BASS, 2, 0, {O(R100, 0, 124, 60, 0, 0, 78, 24, 20), O(R100, 0, 106, 120, 0, 0, 48, 14, 20), O(R500, 0, 84, 127, 0, 0, 30, 0, 16)},
     {0, 0, 80, 0}, 1, 0, {64, 0, 36, 10, 0}, 102},
    {"GRIT BASS", CAT_BASS, 0, 98, {O(R050, 0, 100, 0, WAVE_ODD, 1, 70, 100, 18), O(R100, 0, 0, 0, 0, 0, 40, 127, 18), O(R100, 4, 112, 30, 0, 1, 74, 92, 18)},
     {0, 0, 80, 0}, 1, 44, {64, 0, 40, 0, 0}, 115},
    {"METAL BASS", CAT_BASS, 4, 0, {O(R100, 0, 122, 30, 0, 0, 88, 50, 26), O(R200, 0, 70, 70, 0, 0, 76, 40, 26), O(R350, 0, 74, 90, 0, 0, 64, 0, 26)},
     {0, 0, 80, 0}, 1, 0, {64, 0, 44, 14, 0}, 99},
    /* ---- F29: bells and mallets: movement, ratios that clash, two into one, ratios in tune ---- */
    {"VIBRAPHONE", CAT_BELL, 1, 0, {O(R100, 0, 120, 50, 0, 0, 104, 0, 84), O(R400, 0, 44, 90, 0, 0, 56, 0, 50), O(R400, 0, 62, 60, 0, 0, 80, 0, 66)},
     {0, 2, 90, 64}, 0, 0, {64, 0, 66, 34, 1}, 98},
    {"GAMELAN", CAT_BELL, 3, 0, {O(R100, -7, 112, 40, 0, 0, 108, 0, 92), O(R100, 8, 104, 40, 0, 0, 104, 0, 92), O(R276, 0, 80, 80, 0, 0, 84, 0, 76)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 90, 44, 0}, 92},
    {"KALIMBA", CAT_BELL, 2, 0, {O(R100, 0, 122, 50, 0, 0, 88, 0, 70), O(R200, 0, 56, 70, 0, 0, 74, 0, 60), O(R650, 0, 78, 110, 0, 0, 34, 0, 30)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 50, 26, 0}, 92},
    {"MUSIC BOX", CAT_BELL, 1, 0, {O(R200, 0, 112, 30, 0, 0, 88, 0, 80), O(R1000, 0, 50, 60, 0, 0, 52, 0, 50), O(R600, 0, 76, 40, 0, 0, 74, 0, 66)},
     {0, 0, 80, 0}, 0, 0, {96, 14, 70, 40, 0}, 99},
    /* ---- F33: leads: one into two, touch and glide, feedback as breath, a hollow ratio ---- */
    {"VOWEL LEAD", CAT_LEAD, 3, 0, {O(R100, 0, 112, 20, 0, 6, 60, 120, 30), O(R300, 4, 92, 40, 0, 10, 66, 100, 30), O(R100, 0, 74, 70, 0, 16, 72, 84, 30)},
     {0, 0, 92, 8}, 1, 56, {88, 26, 60, 26, 0}, 108},
    {"TOUCH LEAD", CAT_LEAD, 1, 0, {O(R100, 0, 114, 60, 0, 3, 60, 116, 28), O(R100, 0, 100, 127, 0, 2, 74, 70, 28), O(R100, 7, 88, 50, 0, 3, 60, 110, 28)},
     {0, 0, 92, 5}, 1, 62, {80, 18, 56, 22, 0}, 105},
    {"FLUTE", CAT_LEAD, 1, 127, {O(R100, 0, 120, 40, 0, 32, 60, 118, 36), O(R200, 0, 36, 70, 0, 38, 70, 90, 36), O(R1600, 0, 62, 60, 0, 10, 56, 26, 30)},
     {0, 0, 91, 9}, 0, 0, {64, 0, 80, 44, 0}, 94},
    {"HOLLOW LEAD", CAT_LEAD, 4, 0, {O(R100, 0, 118, 20, 0, 2, 60, 122, 26), O(R200, 0, 76, 50, 0, 0, 80, 96, 26), O(R200, 5, 48, 60, 0, 0, 70, 60, 26)},
     {0, 0, 92, 7}, 1, 44, {90, 28, 56, 20, 1}, 98},
    /* ---- F37: pads: loudness in time, finishing, brightness that comes late, adding sines ---- */
    {"STRINGS", CAT_PAD, 3, 0, {O(R100, -8, 110, 20, 0, 66, 70, 118, 76), O(R100, 8, 76, 20, 0, 70, 70, 118, 76), O(R100, 0, 72, 50, 0, 58, 80, 104, 76)},
     {0, 0, 90, 6}, 0, 0, {64, 0, 90, 46, 2}, 96},
    {"WIDE SKY", CAT_PAD, 0, 0, {O(R100, 0, 110, 0, 0, 74, 70, 118, 92), O(R200, 5, 88, 0, 0, 84, 80, 100, 92), O(R500, -4, 66, 0, 0, 94, 96, 70, 92)},
     {0, 0, 80, 0}, 0, 0, {110, 60, 122, 84, 2}, 99},
    {"LATE BLOOM", CAT_PAD, 4, 0, {O(R100, 0, 116, 20, 0, 60, 70, 120, 84), O(R100, 4, 90, 40, 0, 94, 90, 112, 84), O(R200, -4, 64, 40, 0, 102, 90, 104, 84)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 96, 52, 1}, 93},
    {"DRIFT", CAT_PAD, 0, 0, {O(R100, -9, 108, 0, 0, 62, 70, 122, 86), O(R100, 0, 100, 0, WAVE_HALF, 66, 70, 122, 86), O(R100, 10, 82, 0, 0, 70, 70, 122, 86)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 100, 48, 0}, 93},
    /* ---- F41: drums ---- */
    {"FM SNARE", CAT_DRUM, 1, 127, {HZ(54, 112, 50, 0, 0, 40, 0, 36), HZ(67, 92, 60, 0, 0, 24, 0, 24), HZ(116, 108, 70, 0, 0, 50, 0, 44)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 34, 16, 0}, 97},
    {"DEEP TOM", CAT_DRUM, 2, 0, {O(R050, 0, 127, 40, 0, 0, 66, 0, 58), O(R071, 0, 74, 70, 0, 0, 40, 0, 36), O(R150, 0, 78, 90, 0, 0, 20, 0, 18)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 40, 20, 0}, 97},
    {"HI-HAT", CAT_DRUM, 2, 127, {HZ(127, 118, 60, 0, 0, 30, 0, 26), HZ(119, 112, 0, 0, 0, 60, 60, 40), HZ(124, 110, 0, 0, 0, 60, 60, 40)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 20, 8, 0}, 104},
    {"COWBELL", CAT_DRUM, 0, 40, {HZ(79, 112, 50, WAVE_ODD, 0, 54, 0, 46), HZ(88, 110, 50, WAVE_ODD, 0, 50, 0, 46), HZ(118, 84, 80, 0, 0, 20, 0, 18)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 30, 12, 0}, 94},
    /* ---- F45: plucked, bowed and squeezed ---- */
    {"NYLON PLUCK", CAT_KEYS, 2, 0, {O(R100, 0, 122, 60, 0, 0, 84, 0, 44), O(R300, 0, 58, 110, 0, 0, 50, 0, 40), O(R200, 0, 62, 90, 0, 0, 66, 0, 40)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 52, 26, 0}, 94},
    {"HARP", CAT_KEYS, 1, 0, {O(R100, 0, 120, 60, 0, 0, 98, 0, 100), O(R300, 0, 46, 100, 0, 0, 60, 0, 60), O(R200, 3, 70, 50, 0, 0, 86, 0, 90)},
     {0, 0, 80, 0}, 0, 0, {64, 0, 96, 50, 0}, 97},
    {"ACCORDION", CAT_KEYS, 3, 0, {O(R100, -7, 108, 0, 0, 20, 40, 127, 20), O(R100, 9, 74, 0, 0, 20, 40, 127, 20), O(R200, 0, 84, 0, WAVE_HALF, 16, 40, 127, 20)},
     {0, 2, 92, 10}, 0, 0, {64, 0, 50, 20, 0}, 95},
    {"CELLO", CAT_LEAD, 4, 0, {O(R100, 0, 118, 40, 0, 46, 70, 116, 46), O(R100, 0, 76, 70, 0, 52, 80, 96, 46), O(R300, 0, 46, 60, 0, 40, 76, 70, 40)},
     {0, 0, 90, 10}, 1, 50, {64, 0, 76, 38, 0}, 105},
};
void fm_patch_factory(uint32_t i, patch_t *p)
{
    const row_t *b = &BANK[i < FM_NFACTORY ? i : 0u];
    uint8_t *z = (uint8_t *)p;
    uint32_t k;
    for (k = 0; k < PATCH_SIZE; k++)
        z[k] = 0;
    for (k = 0; k + 1u < PATCH_NAME_LEN; k++)
        p->name[k] = b->name[k];
    p->category = b->cat;
    p->algo = b->algo;
    p->feedback = b->fb;
    for (k = 0; k < FM_OPS; k++)
        p->op[k] = b->op[k];
    p->lfo_wave = b->lfo[0], p->lfo_dest = b->lfo[1], p->lfo_rate = b->lfo[2], p->lfo_depth = b->lfo[3];
    p->mono = b->mono, p->glide = b->glide;
    p->delay_time = b->fx[0], p->delay_mix = b->fx[1], p->reverb_size = b->fx[2], p->reverb_mix = b->fx[3], p->chorus = b->fx[4];
    p->gain = b->gain;
    p->brightness = p->mod_decay = 64;
    fm_patch_seal(p);
}
void fm_patch_init(patch_t *p) { fm_patch_factory(0, p); }
