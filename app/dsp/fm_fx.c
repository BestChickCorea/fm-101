/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: chorus, ping-pong delay, reverb, levels. The reverb's two sides share nothing, so each core runs one. */
#include "fm_engine.h"
#include "fastmath.h"

#define DLY_SCALE 8192.0f
#define RV_SCALE 16384.0f            /* +-2 in the combs: 1.5 is the most a held full-scale note can build up to */

static inline int16_t to16(float x) { return (int16_t)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x); }
static void clear16(int16_t *p, uint32_t n) { while (n--) *p++ = 0; }

void fm_fx_init(fm_t *e)
{
    static const uint16_t LEN[2][6] = {{1116, 1188, 1277, 1356, 556, 441}, {1139, 1211, 1300, 1379, 579, 464}};
    uint32_t c, k, i;
    for (c = 0; c < 2u; c++)
        for (k = 0, i = 0; k < 6u; k++) {
            e->side[c].len[k] = LEN[c][k];
            e->side[c].base[k] = i;
            i += LEN[c][k];
        }
    for (i = 0; i < FM_CH_LEN; i++)
        e->mem->ch[i] = 0.0f;
    e->dly_stale = e->rv_stale = 1;
}

static void chorus(fm_t *e, uint32_t mode)
{
    float *ch = e->mem->ch, *l = e->l, *r = e->r;
    const float rate = mode == 1u ? 0.5f : 0.83f, base = (mode == 1u ? 0.007f : 0.006f) * e->sr, dep = (mode == 1u ? 0.0015f : 0.0026f) * e->sr;
    float a = e->ch_ph, b = a + rate * (float)FM_BLOCK / e->sr, dl = dep * fm_sin_turns(a), step = (dep * fm_sin_turns(b) - dl) / (float)FM_BLOCK;
    uint32_t i, w = e->ch_w;
    e->ch_ph = b >= 1.0f ? b - 1.0f : b;
    for (i = 0; i < FM_BLOCK; i++, w = (w + 1u) % FM_CH_LEN, dl += step) {
        const float x = l[i], pl = (float)(w + FM_CH_LEN) - base - dl, pr = (float)(w + FM_CH_LEN) - base + dl;
        const uint32_t il = (uint32_t)pl, ir = (uint32_t)pr;
        float yl, yr;
        ch[w] = x;
        yl = ch[il % FM_CH_LEN], yr = ch[ir % FM_CH_LEN];
        yl += (ch[(il + 1u) % FM_CH_LEN] - yl) * (pl - (float)il);
        yr += (ch[(ir + 1u) % FM_CH_LEN] - yr) * (pr - (float)ir);
        l[i] = 0.75f * (x + yl);
        r[i] = 0.75f * (x + yr);
    }
    e->ch_w = w;
}

static void delay(fm_t *e)
{
    const patch_t *p = &e->patch;
    int16_t *bl = e->mem->dl, *br = e->mem->dr;
    float *l = e->l, *r = e->r;
    const float v = (float)p->delay_mix * (1.0f / 127.0f), wet = 0.6f * v, fb = 0.65f * v,
                want = fm_minf(fm_delay_ms((float)p->delay_time) * 0.001f * e->sr, (float)(FM_DLY_LEN - 2u));
    float dl = e->damp_l, dr = e->damp_r, t, step;
    uint32_t i, w = e->dly_w;
    if (e->dly_stale) {
        clear16(bl, FM_DLY_LEN);
        clear16(br, FM_DLY_LEN);
        e->dly_stale = 0;
        e->dly_t = want;
        dl = dr = 0.0f;
    }
    t = e->dly_t;
    step = (want - t) * (0.3f / (float)FM_BLOCK);        /* a new time glides there */
    for (i = 0; i < FM_BLOCK; i++, t += step) {
        const float pos = (float)(w + FM_DLY_LEN) - t;
        uint32_t i0 = (uint32_t)pos, i1;
        const float f = pos - (float)i0;
        float yl, yr;
        i0 = i0 >= FM_DLY_LEN ? i0 - FM_DLY_LEN : i0;
        i1 = i0 + 1u == FM_DLY_LEN ? 0u : i0 + 1u;
        yl = (float)bl[i0], yr = (float)br[i0];
        yl = (yl + ((float)bl[i1] - yl) * f) * (1.0f / DLY_SCALE);
        yr = (yr + ((float)br[i1] - yr) * f) * (1.0f / DLY_SCALE);
        dl += 0.45f * (yl - dl);
        dr += 0.45f * (yr - dr);
        bl[w] = to16((0.5f * (l[i] + r[i]) + fb * dr) * DLY_SCALE);
        br[w] = to16(fb * dl * DLY_SCALE);
        l[i] += wet * yl;
        r[i] += wet * yr;
        if (++w == FM_DLY_LEN)
            w = 0;
    }
    e->dly_t = t;
    e->dly_w = w;
    e->damp_l = fm_flush(dl);
    e->damp_r = fm_flush(dr);
}

int fm_mix(fm_t *e)
{
    uint32_t i, w = e->tap_w;
    /* nothing heard for a second and nothing playing: the effects rest, and start clean */
    const int rest = e->silent > (uint32_t)e->sr && !e->ndeal[0];
    for (i = 0; i < FM_BLOCK; i++) {
        const float x = e->bus[0][i] + e->bus[1][i];
        e->l[i] = e->r[i] = x;
        e->tap[w] = x;
        w = (w + 1u) % FM_TAP;
    }
    e->tap_w = w;
    e->rv_on = 0;
    if (rest) {
        e->dly_stale = e->rv_stale = 1;
        return 0;
    }
    if (e->patch.chorus)
        chorus(e, e->patch.chorus);
    if (e->patch.delay_mix)
        delay(e);
    else
        e->dly_stale = 1;
    if (!e->patch.reverb_mix) {
        e->rv_stale = 1;
        return 0;
    }
    if (e->rv_stale) {
        for (i = 0; i < 2u; i++) {
            clear16(e->mem->rv[i], FM_RV_SIDE);
            e->side[i].filt[0] = e->side[i].filt[1] = e->side[i].filt[2] = e->side[i].filt[3] = 0.0f;
        }
        e->rv_stale = 0;
    }
    e->rv_on = 1;
    return 1;
}

void fm_reverb(fm_t *e, uint32_t c)
{
    fm_side_t *s = &e->side[c];
    int16_t *mem = e->mem->rv[c];
    const float *l = e->l, *r = e->r;                    /* read by both cores, written by neither until fm_end */
    const float fb = 0.70f + 0.28f * (float)e->patch.reverb_size * (1.0f / 127.0f);
    uint32_t i, k;
    for (i = 0; i < FM_BLOCK; i++)
        s->out[i] = 0.0f;
    for (k = 0; k < 4u; k++) {                           /* a comb at a time: its state stays in registers */
        int16_t *b = mem + s->base[k];
        const uint32_t len = s->len[k];
        uint32_t at = s->pos[k];
        float f = s->filt[k];
        for (i = 0; i < FM_BLOCK; i++) {
            const float y = (float)b[at];
            f = y * 0.7f + f * 0.3f;
            b[at] = to16((l[i] + r[i]) * (0.015f * RV_SCALE) + f * fb);
            s->out[i] += y;
            if (++at == len)
                at = 0;
        }
        s->pos[k] = at;
        s->filt[k] = fm_flush(f);
    }
    for (k = 4; k < 6u; k++) {
        int16_t *b = mem + s->base[k];
        const uint32_t len = s->len[k];
        uint32_t at = s->pos[k];
        for (i = 0; i < FM_BLOCK; i++) {
            const float y = (float)b[at], x = s->out[i];
            b[at] = to16(x + y * 0.5f);
            s->out[i] = y - x;
            if (++at == len)
                at = 0;
        }
        s->pos[k] = at;
    }
}

static inline float limit(float x)                       /* straight to 0.75, then a knee that never passes 1 */
{
    const float a = fm_fabsf(x);
    float y;
    if (a <= 0.75f)
        return x;
    y = 0.75f + 0.25f * fm_tanhf((a - 0.75f) * 4.0f);
    return x < 0.0f ? -y : y;
}

void fm_end(fm_t *e)
{
    float g = fm_db2lin((float)((int32_t)e->patch.gain - 100) * 0.5f), pk = 0.0f;
    const float wet = 1.8f * (float)e->patch.reverb_mix * (1.0f / 127.0f) / RV_SCALE;
    const int hush = e->hushing;
    uint32_t i;
    if (e->comfort)
        g *= 0.708f;
    for (i = 0; i < FM_BLOCK; i++) {
        float a = e->l[i], b = e->r[i];
        if (e->rv_on)
            a += wet * e->side[0].out[i], b += wet * e->side[1].out[i];
        a *= g, b *= g;
        if (e->comfort) {                                /* 6 dB an octave down from about 6 kHz */
            a = e->cf_l += 0.575f * (a - e->cf_l);
            b = e->cf_r += 0.575f * (b - e->cf_r);
        }
        a = limit(a), b = limit(b);
        if (hush) {
            const float k = 1.0f - (float)(i + 1u) * (1.0f / (float)FM_BLOCK);
            a *= k, b *= k;
        }
        e->l[i] = a, e->r[i] = b;
        pk = fm_maxf(pk, fm_maxf(fm_fabsf(a), fm_fabsf(b)));
    }
    if (hush)
        e->hush = e->hushing = 0, e->panic = 2, e->cf_l = e->cf_r = 0.0f;   /* the next block begins empty */
    e->peak = fm_maxf(pk, e->peak * 0.98f);
    if (pk < FM_FLOOR && !e->ndeal[0])
        e->silent += e->silent < 0x7FFFFFFFu ? FM_BLOCK : 0u;
    else
        e->silent = 0;
}
