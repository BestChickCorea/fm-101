/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: voices, algorithms, envelopes, note handling. The effects: fm_fx.c. Who runs what: fm_engine.h. */
#include "fm_engine.h"
#include "fastmath.h"

#define VOICE_GAIN 0.22f
#define TURNS (1.0f / 6.2831853f)        /* radians to turns */
#ifdef __PI32V2__
#define RAM_CODE __attribute__((section(".app_ram"), noinline))
static inline __attribute__((always_inline)) void *far_ptr(void *f) { void *volatile h = f; return h; }
#define FAR(f) ((__typeof__(&(f)))far_ptr((void *)&(f)))
#else
#define RAM_CODE __attribute__((noinline))
#define FAR(f) (&(f))
#endif
#define INL static inline __attribute__((always_inline))

void fm_fx_init(fm_t *e);

/* ----------------------------------------------------------------- tables --- */
/* Each wave is summed from its harmonics, without its steady part, and scaled so its fullest table peaks at 1 */
static void build_tables(fm_mem_t *m)
{
    uint32_t i, w, k, h;
    for (i = 0; i <= FM_TAB; i++)
        m->sine[i] = fm_sin_turns((float)(i & (FM_TAB - 1u)) / (float)FM_TAB);
    for (w = 0; w < FM_WAVES - 1u; w++) {
        float norm = 1.0f;
        for (k = 0; k < FM_MIPS; k++) {
            float *t = m->wave[w][k], pk = 0.0f;
            uint32_t top = 128u >> k;
            for (i = 0; i < FM_TAB; i++)
                t[i] = 0.0f;
            for (h = 1; h <= top; h++) {
                float a = 0.0f;
                uint32_t q = 0;                          /* phase, table steps: a quarter turn makes a cosine */
                if (w + 1u == WAVE_ODD) {
                    a = h & 1u ? 1.0f / fm_powf((float)h, 1.4f) : 0.0f;
                } else if (!(h & 1u)) {                  /* half and abs: even cosines */
                    a = -(w + 1u == WAVE_HALF ? 0.63661977f : 1.2732395f) / (float)(h * h - 1u);
                    q = FM_TAB / 4u;
                } else if (h == 1u && w + 1u == WAVE_HALF) {
                    a = 0.5f;
                }
                if (a != 0.0f)
                    for (i = 0; i < FM_TAB; i++)
                        t[i] += a * m->sine[(h * i + q) & (FM_TAB - 1u)];
            }
            if (!k) {
                for (i = 0; i < FM_TAB; i++)
                    pk = fm_maxf(pk, fm_fabsf(t[i]));
                norm = 1.0f / pk;
            }
            for (i = 0; i < FM_TAB; i++)
                t[i] *= norm;
            t[FM_TAB] = t[0];
        }
    }
}

void fm_init(fm_t *e, fm_mem_t *m, float sr)
{
    uint8_t *b = (uint8_t *)e;
    uint32_t i;
    for (i = 0; i < sizeof *e; i++)
        b[i] = 0;
    e->mem = m;
    e->sr = sr;
    build_tables(m);
    fm_patch_init(&e->patch);
    for (i = 0; i < FM_VOICES; i++)
        e->v[i].note = e->v[i].next_note = -1;
    e->rng = 0x12345678u;
    e->last_pitch = 60.0f;
    e->silent = (uint32_t)sr;
    fm_fx_init(e);
}

void fm_post_patch(fm_t *e, const patch_t *p)
{
    e->pending_set = 0;
    e->pending = *p;
    e->pending_set = 1;
}
void fm_post_note(fm_t *e, int32_t note, int32_t vel)
{
    uint32_t w = e->q_w;
    if (w - e->q_r >= FM_QLEN)
        return;
    e->q_note[w % FM_QLEN] = (uint8_t)(note & 127);
    e->q_vel[w % FM_QLEN] = (uint8_t)(vel & 127);
    e->q_w = w + 1u;
}
uint32_t fm_active(const fm_t *e)
{
    uint32_t i, n = 0;
    for (i = 0; i < FM_VOICES; i++)
        n += e->v[i].note >= 0;
    return n;
}
int fm_quiet(const fm_t *e)
{
    return e->silent > (uint32_t)(e->sr * 0.5f) && e->q_r == e->q_w && !fm_active(e);
}

/* ------------------------------------------------------------------ notes --- */
static void start(fm_t *e, fm_voice_t *v, int32_t note, int32_t vel, int glide)
{
    uint32_t o;
    v->note = (int8_t)note;
    v->next_note = -1;
    v->gate = 1;
    v->fade = 0;
    v->vel = (uint8_t)vel;
    v->age = e->clock;
    v->target = (float)note;
    v->pitch = glide && e->patch.glide ? e->last_pitch : (float)note;
    for (o = 0; o < FM_OPS; o++) {
        v->stage[o] = ENV_ATTACK;
        v->env[o] = v->amp[o] = 0.0f;
        v->ph[o] = 0;                                    /* every note starts the same: FM's attack depends on it */
    }
    v->z1 = v->z2 = v->fb = 0.0f;                        /* (the voice is silent: nothing here is heard to jump) */
    e->last_pitch = (float)note;
}

static fm_voice_t *pick(fm_t *e, int32_t note)
{
    fm_voice_t *best = 0;
    uint32_t i, pass;
    for (i = 0; i < FM_VOICES; i++)                      /* the same key again: its own voice */
        if (e->v[i].note == note)
            return &e->v[i];
    for (i = 0; i < FM_VOICES; i++)
        if (e->v[i].note < 0)
            return &e->v[i];
    for (pass = 0; pass < 2u && !best; pass++)           /* the oldest let go, else the oldest */
        for (i = 0; i < FM_VOICES; i++)
            if ((pass || !e->v[i].gate) && (!best || (int32_t)(e->v[i].age - best->age) < 0))
                best = &e->v[i];
    return best;
}

static void let_go(fm_voice_t *v)
{
    uint32_t o;
    v->gate = 0;
    for (o = 0; o < FM_OPS; o++)
        if (v->stage[o] != ENV_IDLE)
            v->stage[o] = ENV_RELEASE;
}

void fm_note_on(fm_t *e, int32_t note, int32_t vel)
{
    fm_voice_t *v;
    if (vel <= 0) {
        fm_note_off(e, note);
        return;
    }
    if (e->patch.mono) {
        uint32_t i, k = 0;
        for (i = 0; i < e->nstack; i++)
            if (e->stack[i] != note)
                e->stack[k] = e->stack[i], e->stack_vel[k++] = e->stack_vel[i];
        if (k == 16u)
            for (k = 0; k < 15u; k++)
                e->stack[k] = e->stack[k + 1u], e->stack_vel[k] = e->stack_vel[k + 1u];
        e->stack[k] = (int8_t)note;
        e->stack_vel[k] = (uint8_t)vel;
        e->nstack = k + 1u;
        v = &e->v[0];
        if (k && v->note >= 0 && v->gate && !v->fade) {  /* legato: it slides, and the envelopes carry on */
            v->note = (int8_t)note;
            v->target = e->last_pitch = (float)note;
            return;
        }
    } else {
        v = pick(e, note);
    }
    if (v->note >= 0) {                                  /* sounding: out over this block, then the new note */
        v->fade = 1;
        v->next_note = (int8_t)note;
        v->next_vel = (uint8_t)vel;
        v->age = e->clock;
        v->gate = 1;
        v->note = (int8_t)note;
    } else {
        start(e, v, note, vel, 1);
    }
}

void fm_note_off(fm_t *e, int32_t note)
{
    uint32_t i, k = 0;
    if (e->patch.mono) {
        fm_voice_t *v = &e->v[0];
        for (i = 0; i < e->nstack; i++)
            if (e->stack[i] != note)
                e->stack[k] = e->stack[i], e->stack_vel[k++] = e->stack_vel[i];
        e->nstack = k;
        if (k && v->note == note) {                      /* back to the key still held */
            v->note = e->stack[k - 1u];
            v->target = e->last_pitch = (float)v->note;
            if (v->fade)
                v->next_note = v->note;
            return;
        }
        if (k)
            return;
    }
    for (i = 0; i < FM_VOICES; i++)
        if (e->v[i].note == note && e->v[i].gate) {
            if (e->v[i].fade)
                e->v[i].gate = 0;                        /* (not begun yet: it begins, then is let go) */
            else
                let_go(&e->v[i]);
        }
}
void fm_all_off(fm_t *e)
{
    uint32_t i;
    e->nstack = 0;
    for (i = 0; i < FM_VOICES; i++)
        if (e->v[i].note >= 0) {
            e->v[i].next_note = -1;
            let_go(&e->v[i]);
        }
}
void fm_panic(fm_t *e) { e->panic = 1; }
void fm_hush(fm_t *e)
{
    e->hush = 0;                                         /* (its place in the queue first, then the word) */
    e->hush_q = e->q_w;
    e->hush = 1;
}

/* --------------------------------------------------------------- the guard --- */
/* FM makes frequencies the operators don't have. A carrier at c with a modulator at m and index I reaches about
 * c + (I + 2.6) m; past half the sample rate they fold back as notes nobody played. So each note gets the most of its
 * indices that fits: all of it over most of the keyboard, less for high notes with high ratios. */
#define ROOM 0.5f
#define EDGE 2.6f
static float fit(float room, float c, float m, float idx)
{
    float most;
    if (idx <= 0.0f || m <= 0.0f)
        return 1.0f;
    most = (room - c) / m - EDGE;
    return most <= 0.0f ? 0.0f : most >= idx ? 1.0f : most / idx;
}
float fm_guard(uint32_t algo, float sr, const float hz[FM_OPS], const float idx[FM_OPS])
{
    const float room = ROOM * sr;
    switch (algo) {
    case 1: return fit(room, hz[0], hz[1], idx[1]);
    case 2: {                                            /* both add up in one carrier */
        float m = fm_maxf(idx[1] > 0.0f ? hz[1] : 0.0f, idx[2] > 0.0f ? hz[2] : 0.0f), s = idx[1] * hz[1] + idx[2] * hz[2], most;
        if (s <= 0.0f)
            return 1.0f;
        most = room - hz[0] - EDGE * m;
        return most <= 0.0f ? 0.0f : fm_minf(1.0f, most / s);
    }
    case 3: return fm_minf(fit(room, hz[0], hz[2], idx[2]), fit(room, hz[1], hz[2], idx[2]));
    case 4: {                                            /* s I2 (f2 + s I3 f3) + f1 + EDGE (f2 + min(1, I3) f3) <= room */
        float a = idx[1] * idx[2] * hz[2], b = idx[1] * hz[1], c;
        c = room - hz[0] - EDGE * (hz[1] + fm_minf(1.0f, idx[2]) * hz[2]);
        if (b <= 0.0f)
            return 1.0f;
        if (c <= 0.0f)
            return 0.0f;
        if (a < 1.0f)
            return fm_minf(1.0f, c / b);
        return fm_minf(1.0f, (fm_sqrtf(b * b + 4.0f * a * c) - b) / (2.0f * a));
    }
    default: return 1.0f;
    }
}

/* --------------------------------------------------------- the control step --- */
typedef struct {
    float a[FM_OPS], d[FM_OPS], r[FM_OPS], s[FM_OPS];    /* attack: added a step; the others: the part left after one */
    float level[FM_OPS], idx[FM_OPS], fb, glide, fine[FM_OPS];
    int carrier[FM_OPS];
} set_t;

static void settings(fm_t *e, set_t *s)
{
    static const float NORM[FM_ALGOS] = {0.58f, 0.75f, 1.0f, 0.75f, 1.0f};
    const patch_t *p = &e->patch;
    const float step_ms = 1000.0f * (float)FM_STEP / e->sr, bright = (float)p->brightness * (1.0f / 64.0f),
                slow = fm_exp2f((float)(p->mod_decay - 64) * (1.0f / 32.0f));
    float g = fm_glide_ms((float)p->glide);
    uint32_t o;
    for (o = 0; o < FM_OPS; o++) {
        const fm_op_t *q = &p->op[o];
        float x = (float)q->level * (1.0f / 127.0f), t;
        s->carrier[o] = fm_is_carrier(e->algo, o);
        t = s->carrier[o] ? 1.0f : slow;
        s->a[o] = fm_minf(1.0f, step_ms / fm_env_ms((float)q->a));
        s->d[o] = fm_expf(-4.6f * step_ms / (fm_env_ms((float)q->d) * t));      /* the time is to 1 % */
        s->r[o] = fm_expf(-4.6f * step_ms / (fm_env_ms((float)q->r) * t));
        s->s[o] = (float)q->s * (1.0f / 127.0f);
        s->level[o] = x * x * NORM[e->algo] * VOICE_GAIN;
        s->idx[o] = s->carrier[o] ? 0.0f : fm_index_at((float)q->level) * bright;
        s->fine[o] = fm_exp2f((float)q->fine * (1.0f / 1200.0f));
    }
    g = g < 0.5f ? 0.0f : fm_expf(-4.6f * step_ms / g);
    s->glide = g;
    /* turns: a saw at 80 %, and the last fifth climbs steeply into noise (measured: over about a third of a turn it
     * stops repeating) */
    g = (float)p->feedback * (1.0f / 127.0f);
    s->fb = g <= 0.8f ? g * 0.33f : 0.264f + (g - 0.8f) * 2.0f;
}

static float lfo_step(fm_t *e)
{
    float ph = e->lfo_ph + fm_lfo_hz((float)e->patch.lfo_rate) * (float)FM_STEP / e->sr;
    if (ph >= 1.0f) {
        uint32_t x = e->rng;
        ph -= 1.0f;
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        e->rng = x;
        e->lfo_sh = (float)(int32_t)x * (1.0f / 2147483648.0f);
    }
    e->lfo_ph = ph;
    switch (e->patch.lfo_wave) {
    case LFO_TRI: return 1.0f - 4.0f * fm_fabsf((ph < 0.75f ? ph + 0.25f : ph - 0.75f) - 0.5f);
    case LFO_SQR: return ph < 0.5f ? 1.0f : -1.0f;
    case LFO_SH: return e->lfo_sh;
    default: return fm_sin_turns(ph);
    }
}

static const float *table_for(const fm_mem_t *m, uint32_t wave, float top, float hz)
{
    uint32_t k = 0;
    if (wave == WAVE_SINE || wave >= FM_WAVES)
        return m->sine;
    while (k + 1u < FM_MIPS && hz * (float)(128u >> k) > top)
        k++;
    return m->wave[wave - 1u][k];
}

/* one voice's block, planned: what each operator ramps to at the end of each step */
static void plan(fm_t *e, fm_voice_t *v, const set_t *s, const float *lfo, int cut, int rise)
{
    const patch_t *p = &e->patch;
    const float depth = (float)p->lfo_depth * (1.0f / 127.0f), per = 4294967296.0f / e->sr;
    float hz[FM_OPS], idx[FM_OPS], vg[FM_OPS], guard = 1.0f, peak;
    uint32_t k, o;
    for (k = 0; k < FM_STEPS; k++) {
        float base, bend = p->lfo_dest == DEST_PITCH ? lfo[k] * depth * depth * 2.0f : 0.0f;
        int heard = 0;
        if (v->fade == 2u) {                             /* the last note is out: the one that took it */
            const int gate = v->gate;
            v->fade = 0;
            if (v->next_note < 0) {
                v->note = -1;
            } else {
                start(e, v, v->next_note, v->next_vel, 1);
                if (!gate)
                    let_go(v);
            }
        }
        if (v->note < 0) {                               /* free: silent to the block's end */
            for (; k < FM_STEPS; k++)
                for (v->fbto[k] = 0.0f, o = 0; o < FM_OPS; o++)
                    v->to[k][o] = 0.0f, v->inc[k][o] = 0u;
            break;
        }
        v->pitch = v->target + (v->pitch - v->target) * s->glide;
        base = 440.0f * fm_exp2f((v->pitch + bend + e->tune - 69.0f) * (1.0f / 12.0f));
        for (o = 0; o < FM_OPS; o++) {
            const fm_op_t *q = &p->op[o];
            hz[o] = fm_minf((q->fixed ? fm_fixed_hz((float)q->fixed_hz) : base * fm_ratio_at(q->ratio)) * s->fine[o], 0.49f * e->sr);
            v->inc[k][o] = (uint32_t)(int32_t)(hz[o] * per * 0.5f) << 1;
        }
        if (!k || v->age == e->clock) {                  /* once a block, and for a note that began in it */
            for (o = 0; o < FM_OPS; o++) {
                const float c = (float)v->vel * (1.0f / 127.0f), sens = (float)p->op[o].vel * (1.0f / 127.0f);
                vg[o] = 1.0f - sens + sens * c;
                idx[o] = s->idx[o] * vg[o];
            }
            guard = fm_guard(e->algo, e->sr, hz, idx);
            for (o = 0; o < FM_OPS; o++) {               /* a carrier's harmonics are swung about too: fewer of them */
                peak = hz[o];
                if (s->carrier[o])
                    peak += (e->algo == 1u && o == 0u ? idx[1] * hz[1] : e->algo == 2u ? idx[1] * hz[1] + idx[2] * hz[2]
                             : e->algo == 3u ? idx[2] * hz[2] : e->algo == 4u ? idx[1] * (hz[1] + idx[2] * guard * hz[2]) : 0.0f) * guard;
                v->tab[o] = table_for(e->mem, p->op[o].wave, s->carrier[o] ? 0.45f * e->sr : 0.12f * e->sr, peak);
            }
        }
        for (o = 0; o < FM_OPS; o++) {
            float x = v->env[o], y;
            switch (v->stage[o]) {
            case ENV_ATTACK:
                x += s->a[o];
                if (x >= 1.0f)
                    x = 1.0f, v->stage[o] = ENV_DECAY;
                break;
            case ENV_DECAY: x = s->s[o] + (x - s->s[o]) * s->d[o]; break;
            case ENV_RELEASE:
                x *= s->r[o];
                /* fall through */
            default: break;
            }
            if (v->stage[o] != ENV_ATTACK && x < 0.0002f && (v->stage[o] == ENV_RELEASE || s->s[o] <= 0.0f))
                x = 0.0f, v->stage[o] = ENV_IDLE;
            v->env[o] = x;
            if (s->carrier[o]) {
                y = x * s->level[o] * vg[o];
                if (p->lfo_dest == DEST_LEVEL)
                    y *= 1.0f - depth * (0.5f - 0.5f * lfo[k]);
                heard |= v->stage[o] != ENV_IDLE && s->level[o] > 0.0f;
            } else {
                y = x * idx[o] * guard * TURNS;
                if (p->lfo_dest == DEST_INDEX)
                    y *= 1.0f + depth * 0.95f * lfo[k];
            }
            v->to[k][o] = y;
        }
        /* feedback adds harmonics by the dozen: eased off as operator 3 climbs */
        v->fbto[k] = s->fb * fm_clampf(0.05f * e->sr / hz[2], 0.0f, 1.0f);
        if (v->fade || cut)                              /* a straight line to nothing over the block: no click */
            for (o = 0; o < FM_OPS; o++)
                if (s->carrier[o])
                    v->to[k][o] = v->amp[o] * (1.0f - (float)(k + 1u) / (float)FM_STEPS);
        if (rise)                                        /* and a straight line up again after a change */
            for (o = 0; o < FM_OPS; o++)
                if (s->carrier[o])
                    v->to[k][o] *= (float)(k + 1u) / (float)FM_STEPS;
        if (!heard && !v->fade)
            v->note = -1;                                /* finished (this step still ramps to nothing) */
    }
    if (v->fade)
        v->fade = 2;
}

/* ------------------------------------------------------------- the operators --- */
INL float look(const float *t, uint32_t p)
{
    const uint32_t i = p >> (32u - FM_TAB_LOG2);
    const float f = (float)(int32_t)(p << FM_TAB_LOG2 >> 8) * (1.0f / 16777216.0f), a = t[i];
    return a + (t[i + 1u] - a) * f;
}
/* turns to phase: by way of Q8.24, so an index past half a turn wraps instead of overflowing (+-128 turns) */
INL uint32_t turn(float x) { return (uint32_t)(int32_t)(x * 16777216.0f) << 8; }

/* one step of one voice, added into out. algo is a constant in each case below, so each is a loop of its own */
INL void run(fm_voice_t *restrict v, float *restrict out, uint32_t k, const uint32_t algo)
{
    const float *t1 = v->tab[0], *t2 = v->tab[1], *t3 = v->tab[2];
    const uint32_t i1 = v->inc[k][0], i2 = v->inc[k][1], i3 = v->inc[k][2];
    uint32_t p1 = v->ph[0], p2 = v->ph[1], p3 = v->ph[2], n;
    float g1 = v->amp[0], g2 = v->amp[1], g3 = v->amp[2], fb = v->fb, z1 = v->z1, z2 = v->z2;
    const float per = 1.0f / (float)FM_STEP, d1 = (v->to[k][0] - g1) * per, d2 = (v->to[k][1] - g2) * per,
                d3 = (v->to[k][2] - g3) * per, df = (v->fbto[k] - fb) * per;
    for (n = 0; n < FM_STEP; n++) {
        float x1, x2, x3 = look(t3, p3 + turn((z1 + z2) * 0.5f * fb));      /* the mean of two: no hunting */
        z2 = z1;
        z1 = x3;
        x3 *= g3;
        if (algo == 0u) {
            x2 = look(t2, p2) * g2;
            x1 = look(t1, p1) * g1;
            out[n] += x1 + x2 + x3;
        } else if (algo == 1u) {
            x2 = look(t2, p2) * g2;
            x1 = look(t1, p1 + turn(x2)) * g1;
            out[n] += x1 + x3;
        } else if (algo == 2u) {
            x2 = look(t2, p2) * g2;
            x1 = look(t1, p1 + turn(x2 + x3)) * g1;
            out[n] += x1;
        } else if (algo == 3u) {
            const uint32_t m = turn(x3);
            x2 = look(t2, p2 + m) * g2;
            x1 = look(t1, p1 + m) * g1;
            out[n] += x1 + x2;
        } else {
            x2 = look(t2, p2 + turn(x3)) * g2;
            x1 = look(t1, p1 + turn(x2)) * g1;
            out[n] += x1;
        }
        p1 += i1, p2 += i2, p3 += i3;
        g1 += d1, g2 += d2, g3 += d3, fb += df;
    }
    v->ph[0] = p1, v->ph[1] = p2, v->ph[2] = p3;
    v->amp[0] = v->to[k][0], v->amp[1] = v->to[k][1], v->amp[2] = v->to[k][2], v->fb = v->fbto[k];
    v->z1 = z1, v->z2 = z2;
}

RAM_CODE static void run_voice(fm_voice_t *v, float *out, uint32_t algo)
{
    uint32_t k;
    for (k = 0; k < FM_STEPS; k++, out += FM_STEP)
        if (algo == 0u) run(v, out, k, 0u);
        else if (algo == 1u) run(v, out, k, 1u);
        else if (algo == 2u) run(v, out, k, 2u);
        else if (algo == 3u) run(v, out, k, 3u);
        else run(v, out, k, 4u);
}

void fm_voices(fm_t *e, uint32_t c)
{
    float *b = e->bus[c];
    uint32_t i;
    for (i = 0; i < FM_BLOCK; i++)
        b[i] = 0.0f;
    for (i = 0; i < e->ndeal[c]; i++)
        FAR(run_voice)(&e->v[e->deal[c][i]], b, e->algo);
}

/* ------------------------------------------------------------------ a block --- */
void fm_begin(fm_t *e)
{
    set_t s;
    float lfo[FM_STEPS], g[FM_OPS] = {0.0f, 0.0f, 0.0f};
    uint32_t i, k, o, n = 0, cut = 0, rise = 0;
    const uint8_t hushing = e->hush;                     /* going out over this block: new notes wait for the next */
    if (e->panic) {
        const int all = e->panic == 1u;
        e->panic = 0;
        for (i = 0; i < FM_VOICES; i++) {
            fm_voice_t *v = &e->v[i];
            v->note = v->next_note = -1;
            v->gate = v->fade = 0;
            for (o = 0; o < FM_OPS; o++)
                v->env[o] = v->amp[o] = 0.0f, v->stage[o] = ENV_IDLE;
        }
        e->nstack = 0;
        if (all)
            e->q_r = e->q_w;
        e->dly_stale = e->rv_stale = 1;
    }
    /* another patch or another wiring under held notes: one block fading out, the next fading in */
    if (e->pending_set || e->patch.algo != e->algo) {
        if (fm_active(e) && !e->algo_fade) {
            e->algo_fade = cut = 1;
        } else {
            if (e->pending_set) {
                if (e->pending.mono != e->patch.mono)
                    fm_all_off(e);
                e->patch = e->pending;
                e->pending_set = 0;
            }
            e->algo = e->patch.algo < FM_ALGOS ? e->patch.algo : 0u;
            for (i = 0; i < FM_VOICES && e->algo_fade; i++)
                for (o = 0; o < FM_OPS; o++)
                    e->v[i].amp[o] = 0.0f;
            rise = e->algo_fade;
            e->algo_fade = 0;
        }
    }
    if (hushing) {
        if ((int32_t)(e->hush_q - e->q_r) > 0)
            e->q_r = e->hush_q;
        e->hushing = 1;
    } else if (!cut)
        while (e->q_r != e->q_w) {
            fm_note_on(e, e->q_note[e->q_r % FM_QLEN], e->q_vel[e->q_r % FM_QLEN]);
            e->q_r++;
        }
    if (e->shed) {                                       /* overload: the oldest voice goes, without a click */
        fm_voice_t *old = 0;
        e->shed = 0;
        for (i = 0; i < FM_VOICES; i++)
            if (e->v[i].note >= 0 && !e->v[i].fade && (!old || (int32_t)(e->v[i].age - old->age) < 0))
                old = &e->v[i];
        if (old)
            old->fade = 1, old->next_note = -1;
    }
    settings(e, &s);
    for (k = 0; k < FM_STEPS; k++)
        lfo[k] = lfo_step(e);
    e->lfo_val = lfo[FM_STEPS - 1u];
    e->ndeal[0] = e->ndeal[1] = 0;
    for (i = 0; i < FM_VOICES; i++) {
        fm_voice_t *v = &e->v[i];
        if (v->note < 0)
            continue;
        plan(e, v, &s, lfo, (int)cut, (int)rise);
        k = n++ & 1u;                                    /* dealt out in turn: half each */
        e->deal[k][e->ndeal[k]++] = (uint8_t)i;
        for (o = 0; o < FM_OPS; o++)
            g[o] = fm_maxf(g[o], v->env[o]);
    }
    for (o = 0; o < FM_OPS; o++)
        e->glow[o] = g[o];
    e->clock++;
}

void fm_block(fm_t *e)
{
    fm_begin(e);
    fm_voices(e, 0);
    fm_voices(e, 1);
    if (fm_mix(e)) {
        fm_reverb(e, 0);
        fm_reverb(e, 1);
    }
    fm_end(e);
}
