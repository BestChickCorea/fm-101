/* SPDX-License-Identifier: MPL-2.0 */
#include "fm_ear.h"
#include "fm_coach.h"
#include "fastmath.h"

#define M(id) (1ull << (id))
#define MO(o, k) M(P_OP(o, k))

static uint32_t rnd(uint32_t *s, uint32_t n)
{
    *s = *s * 1664525u + 1013904223u;
    return (*s >> 16) % n;
}
static uint8_t time_byte(float ms)       /* fm_env_ms, inverted */
{
    return (uint8_t)(fm_clampf(127.0f * fm_powf(fm_maxf(ms - 1.0f, 0.0f) * (1.0f / 5999.0f) + 1e-9f, 1.0f / 3.0f) + 0.5f, 0.0f, 127.0f));
}

/* --------------------------------------------------------------- hearing --- */
static int whole(float x) { return fm_fabsf(x - fm_floorf(x + 0.5f)) < 0.012f; }
/* 0 in tune with what it bends (or with the key), 1 half way between harmonics, 2 clashing */
static uint32_t clash(const patch_t *p, uint32_t o)
{
    const int32_t d = fm_drives(p->algo, o);
    const float r = fm_ratio_at(p->op[o].ratio) / (d < 0 ? 1.0f : fm_ratio_at(p->op[d].ratio));
    return whole(r) ? 0u : whole(r * 2.0f) ? 1u : 2u;
}
static float heard(const patch_t *p, uint32_t id)    /* a parameter as the ear meets it, on its own byte scale */
{
    const uint32_t o = id / OP_N, k = id % OP_N;
    if (id < P_ALGO && !fm_is_carrier(p->algo, o)) {
        const float slow = fm_exp2f((float)(p->mod_decay - 64) * (1.0f / 32.0f));
        if (k == OP_LEVEL)
            return (float)p->op[o].level * fm_sqrtf((float)p->brightness * (1.0f / 64.0f));
        if (k == OP_D || k == OP_R)
            return (float)time_byte(fm_env_ms((float)(k == OP_D ? p->op[o].d : p->op[o].r)) * slow);
    }
    return (float)fm_param_get(p, id);
}
static int silent(const patch_t *p, uint32_t o)
{
    uint32_t n;
    if (heard(p, P_OP(o, OP_LEVEL)) < 6.0f)
        return 1;
    for (n = 0; n < FM_OPS; n++) {       /* or it bends only what is itself silent */
        const int32_t d = fm_drives(p->algo, o);
        if (d < 0)
            return 0;
        o = (uint32_t)d;
        if (heard(p, P_OP(o, OP_LEVEL)) < 6.0f)
            return p->algo == 3u ? heard(p, P_OP(1, OP_LEVEL)) < 6.0f : 1;
    }
    return 0;
}
static int matters(const patch_t *me, const patch_t *t, uint32_t id)
{
    if (id < P_ALGO) {
        const uint32_t o = id / OP_N, k = id % OP_N;
        const int mine = !silent(me, o), its = !silent(t, o);
        if (k == OP_VEL)
            return 0;                    /* the phrase is played at one velocity */
        if (k == OP_LEVEL)
            return mine || its;
        if (!mine || !its)
            return 0;                    /* its level says it all */
        if (k == OP_HZ)
            return t->op[o].fixed && me->op[o].fixed;
        if (k == OP_RATIO)
            return !t->op[o].fixed && !me->op[o].fixed;
        if (k == OP_D)
            return t->op[o].s < 120u || me->op[o].s < 120u;
        return 1;
    }
    switch (id) {
    case P_FEEDBACK: return !silent(t, 2) || !silent(me, 2);
    case P_LFO_WAVE: case P_LFO_DEST: case P_LFO_RATE: return t->lfo_depth && me->lfo_depth;
    case P_GLIDE: return t->mono && me->mono;
    case P_DLY_TIME: return t->delay_mix && me->delay_mix;
    case P_REV_SIZE: return t->reverb_mix && me->reverb_mix;
    case P_GAIN: case P_BRIGHT: case P_MOD_DECAY: return 0;       /* (the last two are inside heard()) */
    default: return 1;
    }
}
static float weight(uint32_t id)
{
    if (id == P_ALGO) return 3.0f;
    if (id >= P_ALGO) return id == P_FEEDBACK ? 2.0f : 1.0f;
    switch (id % OP_N) {
    case OP_RATIO: case OP_FIXED: return 3.0f;
    case OP_LEVEL: case OP_WAVE: return 2.0f;
    default: return 1.0f;
    }
}
static float apart(const patch_t *me, const patch_t *t, uint32_t id)       /* 0 the same .. 1 as wrong as it gets */
{
    const float d = fm_fabsf(heard(me, id) - heard(t, id));
    float full;                          /* the distance that is all wrong */
    if (!matters(me, t, id) || d < 0.5f)
        return 0.0f;
    if (id < P_ALGO)
        switch (id % OP_N) {
        case OP_RATIO: return clash(me, id / OP_N) == clash(t, id / OP_N) ? 0.6f : 1.0f;
        case OP_FIXED: case OP_WAVE: return 1.0f;
        case OP_FINE: full = 24.0f; break;
        case OP_LEVEL: full = fm_is_carrier(t->algo, id / OP_N) ? 96.0f : 64.0f; break;
        case OP_S: full = 96.0f; break;
        default: full = 72.0f; break;
        }
    else
        switch (id) {
        case P_ALGO: case P_LFO_WAVE: case P_LFO_DEST: case P_MONO: case P_CHORUS: return 1.0f;
        case P_FEEDBACK: case P_LFO_RATE: full = 72.0f; break;
        default: full = 100.0f; break;
        }
    return fm_minf(1.0f, d / full);
}

/* the ways round my operators that sound the same in this wiring; n counts up until 0 comes back */
static int reorder(const patch_t *p, uint32_t n, patch_t *q)
{
    static const uint8_t P[6][3] = {{0, 1, 2}, {1, 0, 2}, {0, 2, 1}, {2, 1, 0}, {1, 2, 0}, {2, 0, 1}};
    uint32_t o;
    if (n >= 6u)
        return 0;
    *q = *p;
    if (n == 0u || ((n == 1u) && (p->algo == 0u || p->algo == 3u)) || (n == 2u && p->algo == 2u && !p->feedback)
        || (p->algo == 0u && !p->feedback))
        for (o = 0; o < FM_OPS; o++)
            q->op[o] = p->op[P[n][o]];
    return 1;
}
static float lost(const patch_t *me, const fm_round_t *r, int32_t *worst)
{
    float all = 0.0f, bad = 0.0f, top = 0.0f, part[FM_OPS] = {0.0f, 0.0f, 0.0f};
    uint32_t id, o;
    *worst = -1;
    for (id = 0; id < P_N; id++) {
        const float w = weight(id), d = w * apart(me, &r->target, id);
        if (r->mask >> id & 1u && matters(&r->target, &r->target, id)) {
            all += w;
            if (id < P_ALGO && id % OP_N != OP_LEVEL && silent(me, id / OP_N) && !silent(&r->target, id / OP_N))
                part[id / OP_N] += w;    /* a part that is missing is all wrong */
        }
        bad += d;                        /* in the round or not: a stray change is heard too */
        if (d > top)
            top = d, *worst = (int32_t)id;
    }
    for (o = 0; o < FM_OPS; o++)
        if (part[o] > 0.0f) {            /* and its level is the way to it */
            bad += part[o];
            if (part[o] > top) {
                uint32_t at = o;
                top = part[o];
                *worst = (int32_t)P_ALGO;
                while (me->algo == r->target.algo) {     /* the first operator on its way out that is too quiet */
                    const int32_t d = fm_drives(me->algo, at);
                    if (fm_fabsf(heard(me, P_OP(at, OP_LEVEL)) - heard(&r->target, P_OP(at, OP_LEVEL))) >= 0.5f || d < 0) {
                        *worst = (int32_t)P_OP(at, OP_LEVEL);
                        break;
                    }
                    at = (uint32_t)d;
                }
            }
        }
    return all > 0.0f ? fm_minf(1.0f, bad / all) : 0.0f;
}
static float best_order(const patch_t *me, const fm_round_t *r, int32_t *worst, patch_t *as)
{
    float best = 2.0f;
    uint32_t n;
    patch_t q;
    for (n = 0; reorder(me, n, &q); n++) {
        int32_t w;
        const float l = lost(&q, r, &w);
        if (l < best)
            best = l, *worst = w, *as = q;
    }
    return best;
}
uint32_t fm_ear_score(const patch_t *me, const fm_round_t *r)
{
    int32_t w;
    patch_t q;
    uint32_t id, s = (uint32_t)(100.0f * (1.0f - best_order(me, r, &w, &q)) + 0.5f);
    /* what makes it that sound, and no other: the wiring, and the pitch of every part. In a whole sound they are a few
     * among many, so one wrong would hardly show in the sum, though it is the first thing the ear hears */
    if (s >= FM_EAR_PASS && r->tier == 2u)
        for (id = 0; id < P_N; id++)
            if ((id == P_ALGO || (id < P_ALGO && (id % OP_N == OP_RATIO || id % OP_N == OP_FIXED))) && apart(&q, &r->target, id) > 0.0f)
                return FM_EAR_PASS - 5u;
    return s;
}
int32_t fm_ear_worst(const patch_t *me, const fm_round_t *r)
{
    int32_t w = -1;
    patch_t q;
    (void)best_order(me, r, &w, &q);
    return w;
}

void fm_ear_align(const patch_t *me, const fm_round_t *r, patch_t *out)
{
    int32_t w;
    (void)best_order(me, r, &w, out);
}

/* ----------------------------------------------------------------- words --- */
void fm_ear_hint(const patch_t *me, const fm_round_t *r, char out[FM_EAR_TEXT + 1u])
{
    const patch_t *t = &r->target;
    patch_t q;
    int32_t id = -1;
    const char *s = "They sound the same.";
    uint32_t i;
    (void)best_order(me, r, &id, &q);
    if (id >= 0) {
        const uint32_t o = (uint32_t)id / OP_N;
        const int more = heard(t, (uint32_t)id) > heard(&q, (uint32_t)id);
        if (id < (int32_t)P_ALGO) {
            const int car = fm_is_carrier(t->algo, o);
            const uint32_t a = clash(t, o), b = clash(&q, o);
            switch ((uint32_t)id % OP_N) {
            case OP_RATIO:
                if (a > b) s = "The target clashes with the key more than yours. Listen for the bell in it.";
                else if (a < b) s = "The target sits in tune with the key. Yours still rings against it.";
                else if (car) s = more ? "Something in the target sits higher than in yours." : "Something in the target sits lower than in yours.";
                else s = more ? "The target's harmonics are spread wider: more glassy than yours." : "The target's harmonics are packed closer: fuller than yours.";
                break;
            case OP_FIXED: s = t->op[o].fixed ? "Part of the target stays on one pitch, whatever the key. Play a few." : "All of the target follows the keys. Part of yours doesn't."; break;
            case OP_HZ: s = more ? "The part that never moves is higher in the target." : "The part that never moves is lower in the target."; break;
            case OP_FINE: s = fm_fabsf((float)t->op[o].fine) > fm_fabsf((float)q.op[o].fine) ? "The target beats faster than yours. Hold one long note and count."
                              : fm_fabsf((float)t->op[o].fine) < fm_fabsf((float)q.op[o].fine) ? "The target beats more slowly than yours. Hold one long note and count."
                              : "The same speed of beating, detuned the other way."; break;
            case OP_LEVEL:
                if (car) s = more ? "One of the parts is louder in the target than in yours." : "One of the parts is quieter in the target than in yours.";
                else s = more ? "The target is brighter: it has more harmonics than yours." : "The target is plainer: it has fewer harmonics than yours.";
                break;
            case OP_WAVE: s = "The operator's own shape is different. Compare them with the FM turned down."; break;
            case OP_A:
                if (car) s = more ? "The target comes in more slowly than yours." : "The target starts more sharply than yours.";
                else s = more ? "The target's brightness arrives later than yours." : "The target is bright from the very start. Yours blooms late.";
                break;
            case OP_D:
                if (car) s = more ? "The target takes longer to die away while the key is held." : "The target dies away sooner while the key is held.";
                else s = more ? "The target stays bright for longer than yours." : "The target's brightness fades sooner than yours.";
                break;
            case OP_S:
                if (car) s = more ? "Held, the target stays louder than yours." : "Held, the target sinks lower than yours.";
                else s = more ? "Held, the target stays brighter than yours." : "Held, the target settles plainer than yours.";
                break;
            default:
                if (car) s = more ? "Let go: the target rings on longer than yours." : "Let go: the target stops sooner than yours.";
                else s = more ? "After you let go, the target's tail is brighter." : "After you let go, the target's tail is duller.";
                break;
            }
        } else {
            switch (id) {
            case P_ALGO:
                s = t->algo == 0u ? "Nothing bends anything in the target: you hear plain notes, stacked."
                    : q.algo == 0u ? "Something in the target is being bent. Yours only adds notes together."
                    : "The wiring differs. Which operators do you hear, and which only bend the others?";
                break;
            case P_FEEDBACK: s = more ? "The target is buzzier or noisier than yours." : "The target is smoother than yours: less buzz."; break;
            case P_LFO_WAVE: s = "The movement has another shape: does it glide, jump, or wander?"; break;
            case P_LFO_DEST: s = "Something else is moving in the target: the pitch, the brightness, or the volume?"; break;
            case P_LFO_RATE: s = more ? "The target moves faster than yours." : "The target moves more slowly than yours."; break;
            case P_LFO_DEPTH: s = more ? "The target moves further than yours." : "The target moves less than yours."; break;
            case P_MONO: s = t->mono ? "The target plays one note at a time." : "The target lets notes overlap."; break;
            case P_GLIDE: s = more ? "The target slides further between notes." : "The target slides less between notes."; break;
            case P_DLY_TIME: s = more ? "The target's echoes are further apart." : "The target's echoes are closer together."; break;
            case P_DLY_MIX: s = more ? "The target has more echo than yours." : "The target has less echo than yours."; break;
            case P_REV_SIZE: s = more ? "The target is in a bigger room." : "The target is in a smaller room."; break;
            case P_REV_MIX: s = more ? "The target is further away: more reverb." : "The target is closer: less reverb."; break;
            default: s = t->chorus > q.chorus ? "The target is wider and softer: a chorus." : "The target is more solid than yours: less chorus."; break;
            }
        }
    }
    for (i = 0; s[i] && i < FM_EAR_TEXT; i++)
        out[i] = s[i];
    out[i] = 0;
}
const char *fm_ear_clue(const fm_round_t *r)
{
    static const char *const T[FM_EAR_TIERS] = {
        "One thing is different. Is it the tone, the brightness, the shape in time, or a movement?",
        "Two or three things differ, all from one part of the synth. Which part? Then how far?",
        "A whole factory sound, from one plain sine. Find the wiring first, then the ratios."};
    return T[r->tier < FM_EAR_TIERS ? r->tier : 0u];
}

/* ---------------------------------------------------------------- rounds --- */
/* ratios by their place in the table: 0.5 1 1.41 1.5 2 2.76 3 3.5 5 7 14 */
enum { X05 = 0, X1 = 3, X141 = 6, X15 = 7, X2 = 10, X276 = 13, X3 = 15, X35 = 17, X5 = 22, X7 = 27, X14 = 43 };
static uint8_t of(uint32_t *s, const uint8_t *set, uint32_t n) { return set[rnd(s, n)]; }
#define OF(set) of(rng, set, (uint32_t)sizeof set)

static void op_set(patch_t *p, uint32_t o, uint8_t ratio, uint8_t level, uint8_t d, uint8_t s, uint8_t r)
{
    fm_op_t *q = &p->op[o];
    q->ratio = ratio, q->level = level, q->a = 0, q->d = d, q->s = s, q->r = r, q->vel = 0, q->fine = 0, q->wave = WAVE_SINE, q->fixed = 0;
}
void fm_ear_make(fm_round_t *r, uint32_t kind, uint32_t *rng)
{
    static const uint8_t RATIO[] = {X05, X141, X2, X276, X3, X35, X5, X7, X14}, IDX[] = {28, 50, 72, 96, 120}, FB[] = {60, 101, 127},
                         ORG[] = {X2, X3, X5, X7}, RATE[] = {30, 55, 76, 96}, SUS[] = {0, 60, 120};
    static const float MS[] = {40.0f, 160.0f, 600.0f, 2200.0f};
    patch_t *s = &r->start, *g = &r->target;
    r->kind = (uint8_t)kind;
    fm_patch_init(s);
    op_set(s, 0, X1, 110, 60, 127, 40);
    op_set(s, 1, X2, 64, 60, 127, 40);
    op_set(s, 2, X1, 0, 60, 127, 40);
    s->algo = 1;
    s->gain = 104;
    *g = *s;
    switch (kind) {
    case 0:                              /* a ratio */
        s->op[1].ratio = X1; *g = *s;
        g->op[1].ratio = OF(RATIO); r->mask = MO(1, OP_RATIO); break;
    case 1:                              /* an index */
        s->op[1].level = rnd(rng, 2) ? 28 : 96; *g = *s;
        g->op[1].level = OF(IDX); r->mask = MO(1, OP_LEVEL); break;
    case 2:                              /* the wiring */
        s->op[1].ratio = X3; s->op[1].level = 72; s->op[2].ratio = X2; s->op[2].level = 84; *g = *s;
        g->algo = (uint8_t)rnd(rng, FM_ALGOS); r->mask = M(P_ALGO); break;
    case 3:                              /* feedback: operator 3 on its own */
        s->algo = 0; s->op[0].level = s->op[1].level = 0; s->op[2].level = 110; *g = *s;
        g->feedback = OF(FB); r->mask = M(P_FEEDBACK); break;
    case 4:                              /* how fast the brightness fades */
        s->op[1].level = 90; s->op[1].s = 0; s->op[1].d = time_byte(rnd(rng, 2) ? 60.0f : 1500.0f); *g = *s;
        g->op[1].d = time_byte(MS[rnd(rng, 4)]); r->mask = MO(1, OP_D); break;
    case 5:                              /* the carrier's start and end */
        g->op[0].a = time_byte(MS[1u + rnd(rng, 2)]); g->op[0].r = time_byte(MS[1u + rnd(rng, 3)]);
        r->mask = MO(0, OP_A) | MO(0, OP_R); break;
    case 6:                              /* a wave, bare */
        s->op[1].level = 0; *g = *s;
        g->op[0].wave = (uint8_t)(1u + rnd(rng, 3)); r->mask = MO(0, OP_WAVE); break;
    case 7:                              /* what the LFO moves */
        s->lfo_depth = 72; s->lfo_rate = 76; s->op[1].level = 78; *g = *s;
        g->lfo_dest = (uint8_t)(1u + rnd(rng, 2)); r->mask = M(P_LFO_DEST); break;
    case 8:                              /* the LFO's shape */
        s->lfo_depth = 80; s->lfo_rate = 70; s->lfo_dest = (uint8_t)rnd(rng, 2); s->op[1].level = 78; *g = *s;
        g->lfo_wave = (uint8_t)(LFO_SQR + rnd(rng, 2)); r->mask = M(P_LFO_WAVE); break;
    case 9:                              /* beating: two carriers a little apart */
        s->algo = 0; s->op[1].ratio = X1; s->op[1].level = 110; *g = *s;
        g->op[1].fine = (int8_t)(rnd(rng, 2) ? 9 : 24); r->mask = MO(1, OP_FINE); break;
    case 10:                             /* a ratio and its index */
        s->op[1].ratio = X1; s->op[1].level = 36; *g = *s;
        g->op[1].ratio = OF(RATIO); g->op[1].level = OF(IDX); r->mask = MO(1, OP_RATIO) | MO(1, OP_LEVEL); break;
    case 11:                             /* the wiring and the feedback */
        s->op[1].ratio = X2; s->op[2].level = 84; *g = *s;
        g->algo = (uint8_t)rnd(rng, FM_ALGOS); g->feedback = OF(FB); r->mask = M(P_ALGO) | M(P_FEEDBACK); break;
    case 12:                             /* the brightness in time: how much, how fast, how much is left */
        s->op[1].level = 50; *g = *s;
        g->op[1].level = (uint8_t)(72u + 24u * rnd(rng, 3)); g->op[1].d = time_byte(MS[rnd(rng, 3)]); g->op[1].s = (uint8_t)(rnd(rng, 2) * 40u);
        r->mask = MO(1, OP_LEVEL) | MO(1, OP_D) | MO(1, OP_S); break;
    case 13:                             /* the loudness in time */
        g->op[0].a = time_byte(MS[rnd(rng, 3)]); g->op[0].d = time_byte(MS[1u + rnd(rng, 2)]); g->op[0].s = OF(SUS); g->op[0].r = time_byte(MS[rnd(rng, 4)]);
        r->mask = MO(0, OP_A) | MO(0, OP_D) | MO(0, OP_S) | MO(0, OP_R); break;
    case 14:                             /* a movement: its shape, what it moves, how fast */
        s->lfo_depth = 80; s->lfo_rate = 64; s->op[1].level = 78; *g = *s;
        g->lfo_wave = (uint8_t)rnd(rng, LFO_NWAVES); g->lfo_dest = (uint8_t)rnd(rng, LFO_NDESTS); g->lfo_rate = OF(RATE);
        r->mask = M(P_LFO_WAVE) | M(P_LFO_DEST) | M(P_LFO_RATE); break;
    default:                             /* an organ: two harmonics over the key */
        s->algo = 0; s->op[1].ratio = s->op[2].ratio = X1; s->op[1].level = s->op[2].level = 92; *g = *s;
        g->op[1].ratio = OF(ORG); g->op[2].ratio = OF(ORG); r->mask = MO(1, OP_RATIO) | MO(2, OP_RATIO); break;
    }
}
void fm_ear_deal(fm_round_t *r, uint32_t tier, uint32_t *rng)
{
    uint32_t tries = 0;
    do {
        if (tier < 2u) {
            fm_ear_make(r, tier ? 10u + rnd(rng, 6) : rnd(rng, 10), rng);
        } else {
            r->kind = 0;
            r->factory = (uint8_t)(1u + rnd(rng, FM_NFACTORY - 1u));
            fm_patch_init(&r->start);
            fm_patch_factory(r->factory, &r->target);
            r->mask = (1ull << P_N) - 1u;
        }
        r->tier = (uint8_t)tier;
    } while (fm_ear_score(&r->start, r) >= 70u && ++tries < 64u);    /* far enough from where you begin */
    fm_patch_seal(&r->start);
    fm_patch_seal(&r->target);
}
