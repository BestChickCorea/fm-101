/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the screen. Part of app.c, main loop only.
 *    0  header: slot, name, battery          120  four cells: the knobs
 *   30  the page, and the operator            166  the coach: what is happening as you turn (three lines)
 *   44  the picture (76 px), live             204  the scope and what waits */

/* ---- themes ---- Each has three voices that never look alike: carriers (what you hear), modulators (what bends it)
 * and a lesson's target. The default was chosen so all three also stay apart in the three kinds of colour blindness. */
typedef struct { const char *name; uint16_t bg, c[5], fg, mod, target; } theme_t;
static const theme_t THEMES[] = {
    {"ORCHID", RGB(20, 15, 36), {RGB(44, 36, 68), RGB(92, 80, 128), RGB(167, 156, 196), RGB(242, 90, 196), RGB(255, 150, 220)},
     RGB(246, 241, 255), RGB(140, 255, 234), RGB(255, 217, 59)},
    {"HIGH DARK", RGB(0, 0, 0), {RGB(60, 60, 60), RGB(130, 130, 130), RGB(225, 225, 225), RGB(255, 120, 215), RGB(255, 170, 230)},
     RGB(255, 255, 255), RGB(120, 255, 235), RGB(255, 230, 0)},
    {"HIGH LIGHT", RGB(255, 255, 255), {RGB(222, 218, 230), RGB(130, 124, 146), RGB(60, 54, 76), RGB(168, 0, 120), RGB(140, 0, 100)},
     RGB(0, 0, 0), RGB(0, 98, 108), RGB(150, 80, 0)},
    {"BLUEPRINT", RGB(228, 236, 250), {RGB(200, 212, 236), RGB(120, 138, 176), RGB(58, 76, 118), RGB(160, 24, 120), RGB(134, 14, 100)},
     RGB(16, 28, 66), RGB(0, 96, 120), RGB(150, 84, 0)},
    {"PHOSPHOR", RGB(4, 12, 8), {RGB(20, 42, 30), RGB(58, 98, 74), RGB(136, 178, 150), RGB(76, 222, 118), RGB(150, 255, 176)},
     RGB(232, 255, 238), RGB(120, 190, 255), RGB(255, 180, 80)},
    {"TEAL WAX", RGB(14, 22, 28), {RGB(32, 48, 58), RGB(78, 104, 118), RGB(156, 178, 188), RGB(255, 132, 92), RGB(255, 178, 140)},
     RGB(244, 248, 250), RGB(70, 220, 212), RGB(250, 226, 110)}};
#define NTHEMES (sizeof THEMES / sizeof THEMES[0])
static uint16_t th_bg, th_fg, th_mod, th_target;
#undef C_BLACK
#undef C_WHITE
#define C_BLACK th_bg
#define C_WHITE th_fg
#define C_MOD th_mod
static void theme_set(uint32_t i)
{
    const theme_t *t = &THEMES[i % NTHEMES];
    uint32_t k;
    for (k = 0; k < 5u; k++)
        pal[k] = t->c[k];
    th_bg = t->bg, th_fg = t->fg, th_mod = t->mod, th_target = t->target;
}
static uint16_t blend(uint16_t a, uint16_t b, float t)
{
    const int32_t k = (int32_t)(fm_clampf(t, 0.0f, 1.0f) * 32.0f);
    const int32_t r = (a >> 11) + (((b >> 11) - (a >> 11)) * k >> 5), g = (a >> 5 & 63) + (((b >> 5 & 63) - (a >> 5 & 63)) * k >> 5),
                  l = (a & 31) + (((b & 31) - (a & 31)) * k >> 5);
    return (uint16_t)(r << 11 | g << 5 | l);
}
static uint16_t op_col(uint32_t o) { return fm_is_carrier(cur.algo, o) ? C_AMB : C_MOD; }

static void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c), cv_rect(x, y + h - 1, w, 1, c), cv_rect(x, y, 1, h, c), cv_rect(x + w - 1, y, 1, h, c);
}
static uint32_t wrap(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, int32_t lh, uint32_t most, const char *s, uint16_t col)
{
    char line[64];
    uint32_t n = 0, lines = 0;
    while (*s) {
        const char *e = s;
        uint32_t m = n, k;
        while (*e == ' ')
            e++;
        if (n)
            line[m++] = ' ';
        for (k = 0; e[k] && e[k] != ' ' && m < sizeof line - 1u; k++)
            line[m++] = e[k];
        line[m] = 0;
        if (n && text_w(f, line) > w) {
            line[n] = 0;
            if (lines < most)
                cv_text(x, y + (int32_t)lines * lh, f, line, col);
            lines++;
            n = 0;
            continue;
        }
        n = m;
        s = e + k;
    }
    if (n && lines++ < most)
        cv_text(x, y + (int32_t)(lines - 1u) * lh, f, line, col);
    return lines;
}

/* ------------------------------------------------------------- pictures --- */
#define PH 76                            /* a picture's height */
static float op_live(uint32_t o) { return eng.glow[o] * (float)cur.op[o].level * (1.0f / 127.0f); }

/* the wiring: carriers on the bottom row above OUT, modulators over what they bend, brighter as each one works */
static void v_wiring(void)
{
    static const uint8_t AT[FM_ALGOS][3][2] = {            /* x, row (0 top) */
        {{30, 1}, {100, 1}, {170, 1}}, {{60, 1}, {60, 0}, {150, 1}}, {{105, 1}, {60, 0}, {150, 0}},
        {{60, 1}, {150, 1}, {105, 0}}, {{170, 1}, {100, 1}, {30, 1}}};
    const uint32_t a = cur.algo;
    uint32_t o;
    int32_t x[3], y[3];
    for (o = 0; o < 3u; o++)
        x[o] = AT[a][o][0], y[o] = AT[a][o][1] ? 36 : 2;
    if (a != 4u)
        cv_rect(20, 71, 200, 1, C_DIM);
    for (o = 0; o < 3u; o++) {           /* the wires, then the boxes over them */
        const int32_t d = fm_drives(a, o);
        const uint16_t c = blend(C_DIM, op_col(o), 0.25f + op_live(o));
        if (a == 4u) {
            cv_rect(x[o] + 26, y[o] + 13, 45, 2, c);
        } else if (d < 0) {
            cv_rect(x[o] + 25, y[o] + 28, 2, 8, c);
        } else {
            cv_line(x[o] + 26, y[o] + 26, x[d] + 26, y[d], c), cv_line(x[o] + 27, y[o] + 26, x[d] + 27, y[d], c);
            if (a == 3u)
                cv_line(x[o] + 26, y[o] + 26, x[1] + 26, y[1], c), cv_line(x[o] + 27, y[o] + 26, x[1] + 27, y[1], c);
        }
    }
    if (cur.feedback) {                  /* operator 3 round into itself */
        const uint16_t c = blend(C_DIM, op_col(2), (float)cur.feedback * (1.0f / 127.0f) + 0.2f);
        cv_rect(x[2] + 52, y[2] + 6, 6, 2, c), cv_rect(x[2] + 57, y[2] + 6, 2, 16, c), cv_rect(x[2] + 52, y[2] + 20, 6, 2, c);
    }
    for (o = 0; o < 3u; o++) {
        char t[16];
        const uint16_t c = op_col(o);
        cv_rect(x[o], y[o], 53, 28, blend(C_BLACK, c, 0.12f + 0.5f * op_live(o)));
        frame(x[o], y[o], 53, 28, o == ui.op ? C_WHITE : cur.op[o].level ? c : C_DIM);
        put_n(put(t, "OP "), (int32_t)o + 1);
        cv_text(x[o] + 4, y[o] + 2, &FONT_T, t, C_WHITE);
        fm_param_text(&cur, P_OP(o, cur.op[o].fixed ? OP_HZ : OP_RATIO), t);
        cv_text(x[o] + 4, y[o] + 14, &FONT_T, t, cur.op[o].level ? c : C_GRAY);
    }
    if (a == 4u)
        cv_text(214, y[0] - 12, &FONT_T, "OUT", C_GRAY);
}

/* the sound's harmonics as it plays: a bar at every half harmonic of the key, over the places where this wiring puts
 * new ones (ticks: the operator in hand's sidebands, as many as its index makes) */
static float harm_level(const float *x, float hz)        /* how much of this frequency there is, 0 .. 1 over 54 dB */
{
    const float k = 2.0f * fm_cosf(6.2831853f * fm_minf(hz / SR, 0.5f));
    float s1 = 0.0f, s2 = 0.0f, p;
    uint32_t i;
    for (i = 0; i < FM_TAP; i++) {       /* Goertzel */
        const float s0 = x[i] + k * s1 - s2;
        s2 = s1, s1 = s0;
    }
    p = (s1 * s1 + s2 * s2 - k * s1 * s2) * (1.0f / (430.0f * 430.0f));
    return fm_clampf((3.0103f * fm_log2f(p + 1e-12f) + 66.0f) * (1.0f / 54.0f), 0.0f, 1.0f);
}
/* a part of the sound that falls between the bars, as a bell's do: measured and drawn where it is. n: how many so far */
static uint32_t harm_between(const float *x, float f0, float at, uint32_t n)
{
    const float near_ = fm_fabsf(at * 2.0f - (float)(int32_t)(at * 2.0f + 0.5f));
    int32_t h;
    if (n >= 16u || at >= 16.4f || at < 0.2f || near_ < 0.12f || at * f0 >= 0.48f * SR || eng.silent >= 4096u)
        return n;
    h = (int32_t)(harm_level(x, at * f0) * 54.0f);
    cv_rect(4 + (int32_t)(at * 14.0f), 58 - h, 4, h, C_HI);
    return n + 1u;
}
static void v_harm(void)
{
    static float bar[33];
    static PLAT_POOL float x[FM_TAP];
    const float f0 = 440.0f * fm_exp2f(((float)ui.note - 69.0f) * (1.0f / 12.0f));
    const uint32_t w0 = eng.tap_w;
    uint32_t b, i, between = 0;
    char t[8];
    if (eng.silent < 4096u)              /* a Blackman window: 46 ms, narrow enough that one harmonic is one bar from C3
                                          * up (a softer window drew bars between the harmonics, where there is nothing) */
        for (i = 0; i < FM_TAP; i++) {
            const float c = fm_sin_turns((float)i * (1.0f / (float)FM_TAP) + (i < FM_TAP * 3u / 4u ? 0.25f : -0.75f));
            x[i] = eng.tap[(w0 + i) % FM_TAP] * (0.34f - 0.5f * c + 0.16f * c * c);
        }
    for (b = 1; b < 33u; b++) {
        const float hz = f0 * 0.5f * (float)b, lv = hz < 0.48f * SR && eng.silent < 4096u ? harm_level(x, hz) : 0.0f;
        int32_t h;
        bar[b] = lv > bar[b] ? lv : bar[b] * 0.8f;
        h = (int32_t)(bar[b] * 54.0f);
        cv_rect(4 + (int32_t)b * 7, 58 - h, 5, h, b & 1u ? blend(C_BLACK, C_HI, 0.6f) : C_HI);
        cv_rect(4 + (int32_t)b * 7, 59, 5, 1, C_LINE);
        if (b == 2u || !(b % 8u)) {
            put_n(t, (int32_t)b / 2);
            cv_text(4 + (int32_t)b * 7, 65, &FONT_T, t, C_GRAY);
        }
    }
    for (i = 0; i < FM_OPS; i++) {       /* where they come from */
        const int32_t d = fm_drives(cur.algo, i);
        const fm_op_t *q = &cur.op[i];
        const float r = q->fixed ? fm_fixed_hz((float)q->fixed_hz) / f0 : fm_ratio_at(q->ratio);
        int32_t n;
        if (d < 0) {
            if (q->level && r < 16.4f) {
                between = harm_between(x, f0, r, between);
                cv_rect(4 + (int32_t)(r * 14.0f) + 1, 60, 3, 4, C_AMB);
            }
        } else if (q->level) {
            const float c = cur.op[d].fixed ? fm_fixed_hz((float)cur.op[d].fixed_hz) / f0 : fm_ratio_at(cur.op[d].ratio);
            const int32_t most = (int32_t)(fm_index_at((float)q->level) * (float)cur.brightness * (1.0f / 64.0f) + 1.0f);
            for (n = -most; n <= most; n++) {
                const float at = fm_fabsf(c + (float)n * r);
                if (n)
                    between = harm_between(x, f0, at, between);
                if (n && i == ui.op && at < 16.4f && at > 0.2f)
                    cv_rect(4 + (int32_t)(at * 14.0f) + 1, 60, 3, 4, C_MOD);
            }
        }
    }
    if (hub_open_target() && !fm_is_carrier(hub.r.target.algo, ui.op) && hub.r.target.op[ui.op].level) {
        const fm_op_t *q = &hub.r.target.op[ui.op];          /* where the target's fell, above them */
        const float c = fm_ratio_at(hub.r.target.op[fm_drives(hub.r.target.algo, ui.op)].ratio), m = fm_ratio_at(q->ratio);
        const int32_t most = (int32_t)(fm_index_at((float)q->level) + 1.0f);
        int32_t n;
        for (n = -most; n <= most; n++) {
            const float at = fm_fabsf(c + (float)n * m);
            if (n && at < 16.4f && at > 0.2f && !q->fixed)
                cv_rect(4 + (int32_t)(at * 14.0f) + 1, 14, 3, 5, th_target);
        }
    }
    cv_text(4, 0, &FONT_T, eng.silent < 4096u ? "HARMONICS, LIVE" : "PLAY A KEY: HARMONICS APPEAR", C_GRAY);
}

static void v_wave(void)                 /* one cycle of the operator's own wave */
{
    const uint32_t w = cur.op[ui.op].wave;
    const float *t = w ? mem.wave[w - 1u][0] : mem.sine;
    int32_t x, was = 0;
    cv_rect(8, 38, 224, 1, C_LINE);
    for (x = 0; x < 224; x++) {
        const int32_t y = 38 - (int32_t)(t[(uint32_t)x * FM_TAB * 2u / 224u % FM_TAB] * 32.0f);
        if (x)
            cv_line(7 + x, was, 8 + x, y, op_col(ui.op)), cv_line(7 + x, was + 1, 8 + x, y + 1, op_col(ui.op));
        was = y;
    }
}

/* the envelopes of all three, the one in hand bright, and a dot where the newest note is now */
static void v_env(void)
{
    const float slow = fm_exp2f((float)(cur.mod_decay - 64) * (1.0f / 32.0f));
    const fm_voice_t *v = 0;
    uint32_t i, o;
    float all = 0.0f;
    for (i = 0; i < FM_VOICES; i++)
        if (eng.v[i].note >= 0 && (!v || (int32_t)(eng.v[i].age - v->age) > 0))
            v = &eng.v[i];
    for (o = 0; o < FM_OPS; o++) {
        const float k = fm_is_carrier(cur.algo, o) ? 1.0f : slow;
        all = fm_maxf(all, fm_env_ms((float)cur.op[o].a) + (fm_env_ms((float)cur.op[o].d) * 0.6f + fm_env_ms((float)cur.op[o].r) * 0.6f) * k);
    }
    all *= 1.25f;
    cv_rect(8, 68, 224, 1, C_LINE);
    for (i = 0; i < FM_OPS; i++) {
        int32_t x, was = 68, up, dn;
        const fm_op_t *q;
        float k, a, d, r, s;
        uint16_t c;
        o = (ui.op + 1u + i) % FM_OPS;   /* the one in hand last, on top */
        q = &cur.op[o];
        k = fm_is_carrier(cur.algo, o) ? 1.0f : slow;
        a = fm_env_ms((float)q->a), d = fm_env_ms((float)q->d) * k, r = fm_env_ms((float)q->r) * k, s = (float)q->s * (1.0f / 127.0f);
        c = o == ui.op ? op_col(o) : blend(C_BLACK, op_col(o), 0.35f);
        up = (int32_t)(a / all * 224.0f);
        dn = up + (int32_t)(d * 0.6f / all * 224.0f) + 24;
        for (x = 0; x < 224; x++) {
            const float ms = all * (float)x * (1.0f / 224.0f);
            const float y = ms < a ? ms / a : x < dn ? s + (1.0f - s) * fm_expf(-4.6f * (ms - a) / d)
                            : (s + (1.0f - s) * fm_expf(-4.6f * (all * (float)dn * (1.0f / 224.0f) - a) / d)) * fm_expf(-4.6f * all * (float)(x - dn) * (1.0f / 224.0f) / r);
            const int32_t py = 67 - (int32_t)(fm_clampf(y, 0.0f, 1.0f) * 56.0f);
            cv_line(8 + (x ? x - 1 : 0), was, 8 + x, py, c);
            if (o == ui.op)
                cv_line(8 + (x ? x - 1 : 0), was + 1, 8 + x, py + 1, c);
            was = py;
        }
        if (o == ui.op && (tr_shown((int32_t)P_OP(o, OP_A)) || tr_shown((int32_t)P_OP(o, OP_D)) || tr_shown((int32_t)P_OP(o, OP_S))
                           || tr_shown((int32_t)P_OP(o, OP_R)))) {
            const fm_op_t *g = &hub.r.target.op[o];          /* the target's, dotted, on the same scale */
            const float ta = fm_env_ms((float)g->a), td = fm_env_ms((float)g->d), tr = fm_env_ms((float)g->r), ts = (float)g->s * (1.0f / 127.0f);
            const float hold = all * (float)dn * (1.0f / 224.0f);
            for (x = 0; x < 224; x += 4) {
                const float ms = all * (float)x * (1.0f / 224.0f), in = ms < hold ? ms : hold;
                float y = in < ta ? in / ta : ts + (1.0f - ts) * fm_expf(-4.6f * (in - ta) / td);
                if (ms > hold)
                    y *= fm_expf(-4.6f * (ms - hold) / tr);
                cv_rect(8 + x, 66 - (int32_t)(fm_clampf(y, 0.0f, 1.0f) * 56.0f), 2, 2, th_target);
            }
        }
        if (v) {                         /* where it is: found on the curve by its stage and level */
            const float e = fm_clampf(v->env[o], 0.0f, 1.0f);
            const int32_t py = 67 - (int32_t)(e * 56.0f);
            int32_t px = up;
            if (v->stage[o] == ENV_ATTACK) px = (int32_t)(e * (float)up);
            else if (v->stage[o] == ENV_DECAY) px = e - s < 0.004f ? dn : clamp(up + (int32_t)(-fm_logf((e - s) / (1.0f - s + 0.0001f) + 0.0001f) * d * 0.21739f / all * 224.0f), up, dn);
            else if (v->stage[o] == ENV_RELEASE) px = clamp(dn + (int32_t)(-fm_logf(e / (s + 0.01f) + 0.0001f) * r * 0.21739f / all * 224.0f), dn, 223);
            else continue;
            cv_rect(8 + px - 3, py - 3, 7, 7, o == ui.op ? C_WHITE : op_col(o));
        }
    }
}

static void v_lfo(void)
{
    const float d = (float)cur.lfo_depth * (1.0f / 127.0f), at = eng.lfo_ph;
    int32_t x, was = 36;
    cv_rect(8, 36, 224, 1, C_LINE);
    for (x = 0; x < 224; x++) {
        const float p = (float)(x % 112) * (1.0f / 112.0f);
        const float y = cur.lfo_wave == LFO_SINE ? fm_sin_turns(p) : cur.lfo_wave == LFO_TRI ? 1.0f - 4.0f * fm_fabsf((p < 0.75f ? p + 0.25f : p - 0.75f) - 0.5f)
                        : cur.lfo_wave == LFO_SQR ? (p < 0.5f ? 1.0f : -1.0f) : (x < 112 ? 0.6f : -0.35f);
        const int32_t py = 36 - (int32_t)(y * (4.0f + 28.0f * d));
        cv_line(8 + (x ? x - 1 : 0), x ? was : py, 8 + x, py, d > 0.0f ? C_HI : C_DIM);
        was = py;
    }
    cv_rect(8 + (int32_t)(at * 112.0f) - 3, 36 - (int32_t)(eng.lfo_val * (4.0f + 28.0f * d)) - 3, 7, 7, C_WHITE);
}

static void v_echo(void)                 /* the note, then its echoes left (up) and right (down), to scale over 1.4 s */
{
    const float v = (float)cur.delay_mix * (1.0f / 127.0f), ms = fm_delay_ms((float)cur.delay_time);
    float h = 0.6f * v, t = ms;
    uint32_t n;
    cv_rect(8, 36, 224, 1, C_LINE);
    cv_rect(10, 6, 5, 60, C_HI);
    for (n = 0; n < 24u && t < 1400.0f && h > 0.01f; n++, t += ms, h *= 0.65f * v) {
        const int32_t x = 10 + (int32_t)(t * (220.0f / 1400.0f)), k = (int32_t)(h * 50.0f) + 1;
        cv_rect(x, n & 1u ? 37 : 36 - k, 4, k, C_MOD);
    }
    cv_text(196, 0, &FONT_T, "LEFT", C_GRAY), cv_text(196, 62, &FONT_T, "RIGHT", C_GRAY);
}
static void v_room(void)
{
    const float wet = (float)cur.reverb_mix * (1.0f / 127.0f), g = fm_log2f(0.70f + 0.28f * (float)cur.reverb_size * (1.0f / 127.0f));
    int32_t x;
    cv_rect(8, 68, 224, 1, C_LINE);
    cv_rect(10, 8, 5, 60, C_HI);
    for (x = 8; x < 218; x += 3) {       /* the combs' own decay: about 28 ms a pass, over 3 s */
        const int32_t h = (int32_t)(wet * 52.0f * fm_exp2f(g * (float)x * (3000.0f / 218.0f / 28.0f)));
        cv_rect(14 + x, 68 - h, 2, h, blend(C_LINE, C_MOD, 0.3f + wet));
    }
}
static void v_glide(void)                /* two notes a fifth apart, and how the pitch gets from one to the other */
{
    const float ms = fm_glide_ms((float)cur.glide);
    int32_t x, was = 56;
    cv_rect(8, 16, 224, 1, C_LINE), cv_rect(8, 56, 224, 1, C_LINE);
    cv_text(8, 60, &FONT_T, "FIRST KEY", C_GRAY), cv_text(180, 3, &FONT_T, "NEXT KEY", C_GRAY);
    for (x = 0; x < 224; x++) {
        const float t = (float)(x - 60) * (600.0f / 164.0f);
        const int32_t y = x < 60 ? 56 : 16 + (int32_t)(40.0f * (ms < 0.5f ? 0.0f : fm_expf(-4.6f * t / ms)));
        cv_line(8 + (x ? x - 1 : 0), was, 8 + x, y, C_HI), cv_line(8 + (x ? x - 1 : 0), was + 1, 8 + x, y + 1, C_HI);
        was = y;
    }
}

static void v_gen(void)                  /* the generator: what it plays, and where it is now */
{
    const uint8_t *p = set.gen;
    const uint32_t now_ = gen.step ? gen.step - 1u : 0u;
    const int run = gen.run != 0;
    uint32_t i, n;
    char t[16];
    switch (p[GEN_MODE]) {
    case GEN_ARP: {                      /* the cycle, high notes high */
        uint8_t l[GEN_LIST], lo = 127, hi = 0;
        n = gen_arp_list(&gen, p, l);
        if (!n) {
            cv_text(120 - text_w(&FONT_S, "PRESS PLAY") / 2, 28, &FONT_S, "PRESS PLAY", C_GRAY);
            return;
        }
        for (i = 0; i < n; i++)
            lo = l[i] < lo ? l[i] : lo, hi = l[i] > hi ? l[i] : hi;
        for (i = 0; i < n; i++) {
            const int32_t w = 224 / (int32_t)n, g = (w - 1) * p[GA_GATE] / 16, y = 64 - (l[i] - lo) * 54 / (hi > lo ? hi - lo : 1);
            const int on = run && !set.lowmo && (p[GA_PAT] == 3u ? l[i] == gen.last : now_ % n == i);
            cv_rect(8 + (int32_t)i * w, y, g < 2 ? 2 : g, 6, on ? C_WHITE : C_HI);
        }
        return;
    }
    case GEN_CHORDS: {                   /* the progression, then the bar's rhythm */
        const uint32_t bar = run ? (now_ >> 3) % gen_prog_len(p) : 99u, wide = gen_prog_len(p) == 12u;
        n = gen_prog_len(p);
        for (i = 0; i < n; i++) {
            const int32_t w = wide ? 37 : 56, x = 8 + (int32_t)(wide ? i % 6u : i) * w, y = wide ? 2 + (int32_t)(i / 6u) * 23 : 6;
            gen_chord_name(p, i, t);
            cv_rect(x, y, w - 3, wide ? 20 : 34, i == bar ? C_DIM : C_LINE);
            cv_text(x + (w - 3 - text_w(wide ? &FONT_T : &FONT_B, t)) / 2, y + (wide ? 4 : 8), wide ? &FONT_T : &FONT_B, t, i == bar ? C_WHITE : C_HI);
        }
        for (i = 0; i < 8u; i++) {
            const int at = run && !set.lowmo && (now_ & 7u) == i;
            cv_rect(8 + (int32_t)i * 28, 56, 24, 12, gen_rhythm_hit(p, i) ? at ? C_WHITE : C_MOD : at ? C_GRAY : C_LINE);
        }
        return;
    }
    case GEN_EUCLID:
        n = p[GE_STEPS];
        for (i = 0; i < n; i++) {
            const int32_t w = 224 / (int32_t)n, x = 8 + (int32_t)i * w, k = w > 40 ? 40 : w;
            const int hit = gen_euclid_hit(i, n, p[GE_HITS], p[GE_ROT]), at = run && !set.lowmo && now_ % n == i;
            cv_rect(x, hit ? 12 : 44, k - 2, hit ? 44 : 12, hit ? at ? C_WHITE : C_HI : at ? C_GRAY : C_LINE);
            if (!(i & 3u))
                cv_rect(x, 64, k - 2, 2, C_DIM);         /* the beats, at four steps each */
        }
        return;
    default:                             /* the loop as it stands, from the note playing now */
        n = p[GT_LEN];
        for (i = 0; i < n; i++) {
            const uint32_t reg = gen.reg ? gen.reg : 0x5A2Du, r = reg << i | (reg & ((1u << n) - 1u)) >> (n - i);
            const int32_t w = 224 / (int32_t)n, y = 64 - (gen_turing_note(&gen, p, (uint16_t)r) - gen.root) * 58 / (12 * (p[GT_RANGE] + 1));
            cv_rect(8 + (int32_t)i * w, y, w > 40 ? 38 : w - 2, 6, !i && run ? C_WHITE : C_HI);
        }
        cv_text(180, 0, &FONT_T, p[GT_CHANGE] ? "" : "LOCKED", th_target);
        return;
    }
}

/* ----------------------------------------------------------------- pages --- */
static uint32_t coach_lines;
static const char *page_says(void)       /* before anything is turned */
{
    const uint32_t skip = gen.run ? sizeof "PLAY starts it. " - 1u : 0u;     /* (it has) */
    switch (ui.page) {
    case PG_HOME: return "The boxes on the bottom line are heard, the others bend them. ALGORITHM rewires, PRESETS picks one.";
    case PG_EDIT: return fm_is_carrier(cur.algo, ui.op) ? "This one is a carrier: you hear it. Turn a knob and watch the harmonics."
                                                        : "This one is a modulator: you hear only what it does to another. LEVEL is its index.";
    case PG_ENV: return fm_is_carrier(cur.algo, ui.op) ? "How this operator's loudness moves through each note." : "How the brightness it adds moves through each note.";
    case PG_LFO: return "A slow wave that moves something for you. The dot is where it is now.";
    case PG_DLY: return "Echoes, and a chorus.";
    case PG_REV: return "The room around the sound.";
    case PG_ARP: return &"PLAY starts it. It keeps your chord when you let go, so turn anything and listen. SEL + KNOB 4: tempo."[skip];
    case PG_CHORDS: return &"PLAY starts it. Press a key to change key. SEL + KNOB 4: tempo, or tap it with SEL + PLAY."[skip];
    case PG_EUCLID: return &"PLAY starts it. The tall steps are hits. It keeps your chord when you let go. SEL + KNOB 4: tempo."[skip];
    case PG_TURING: return &"PLAY starts it. The first bar is the note playing now. A key moves it all. SEL + KNOB 4: tempo."[skip];
    default: return "How the keys play.";
    }
}
static void draw_cells(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        const int32_t id = knob_param(i, ui.sel_down), x = 4 + (int32_t)i * 58;
        const int me = id != NONE && id == ui.touched;
        char t[16];
        cv_rect(x, 0, 56, 42, C_LINE);
        if (id == NONE)
            continue;
        {
            int32_t lo, hi, w;
            const int bip = id == P_BRIGHT || id == P_MOD_DECAY || (id < P_ALGO && (uint32_t)id % OP_N == OP_FINE);
            ctl_range(id, &lo, &hi);
            w = (ctl_get(id) - lo) * 50 / (hi - lo);
            ctl_text(id, t);
            cv_text(x + 3, 3, &FONT_T, ctl_name(id), me ? C_WHITE : C_GRAY);
            if (tr_shown(id)) {          /* a round over: yours, and the target under it */
                cv_text(x + 3, 14, &FONT_T, t, C_WHITE);
                fm_param_text(&hub.r.target, (uint32_t)id, t);
                cv_text(x + 3, 25, &FONT_T, t, th_target);
                cv_rect(x + 3, 38, 50, 2, C_DIM);
                cv_rect(x + 2 + (fm_param_get(&hub.r.target, (uint32_t)id) - lo) * 47 / (hi - lo), 37, 4, 4, th_target);
                continue;
            }
            cv_text(x + 3, 15, text_w(&FONT_S, t) <= 51 ? &FONT_S : &FONT_T, t, C_WHITE);
            cv_rect(x + 3, 36, 50, 2, C_DIM);
            if (bip)
                cv_rect(x + 3 + (w < 25 ? w : 25), 36, w < 25 ? 25 - w : w - 25 + 1, 2, C_HI);
            else
                cv_rect(x + 3, 36, w, 2, id < P_ALGO ? op_col((uint32_t)id / OP_N) : C_HI);
            if (me)
                frame(x, 0, 56, 42, C_WHITE);
        }
    }
}

static void draw_save(void)
{
    char t[20];
    uint32_t i;
    slot_name(FM_NFACTORY + ui.slot_to, t);
    cv_text(8, 4, &FONT_T, "KEEP THIS SOUND AS", C_GRAY);
    cv_text(8, 18, &FONT_B, t, C_HI);
    cv_text(50, 18, &FONT_B, user[ui.slot_to].name, C_GRAY);
    cv_text(8, 48, &FONT_T, "NAME", C_GRAY);
    for (i = 0; i < PATCH_NAME_LEN - 1u; i++) {
        const int32_t x = 8 + (int32_t)i * 20;
        const char c[2] = {ui.name[i] ? ui.name[i] : ' ', 0};
        cv_rect(x, 62, 18, 26, i == ui.name_pos ? C_DIM : C_LINE);
        cv_text(x + 4, 66, &FONT_B, c, C_WHITE);
    }
    wrap(8, 104, 224, &FONT_T, 12, 3, "SELECT: which place. KNOB 1: which letter. KNOB 2: change it. SAVE again keeps it, HOME leaves.", C_GRAY);
    wrap(8, 150, 224, &FONT_T, 12, 3, "It plays from memory at once. The permanent copy is written when the sound stops, so it never clicks.", C_GRAY);
}
static const char *const GLO_HELP[G_N] = {"The screen's colours.", "EVEN smooths the FM-1's rough sense of touch. FULL RANGE is as it comes. FIXED: all alike.", "Which channel is heard and sent.",
                                          "Match other instruments.", "For long sessions: a softer top, a little quieter.", "The pictures move four times a second."};
static void draw_glo(void)
{
    uint32_t i;
    char t[24];
    cv_text(8, 2, &FONT_T, "SETTINGS   SELECT: WHICH   KNOB 1: CHANGE", C_AMB);
    for (i = 0; i < G_N; i++) {
        const int32_t y = 20 + (int32_t)i * 22;
        if (i == ui.glo)
            cv_rect(4, y - 3, 232, 20, C_LINE);
        glo_text(i, t);
        cv_text(10, y, &FONT_S, G_NAME[i], i == ui.glo ? C_WHITE : C_GRAY);
        cv_text(230 - text_w(&FONT_S, t), y, &FONT_S, t, i == ui.glo ? C_HI : C_GRAY);
    }
    wrap(8, 160, 224, &FONT_T, 12, 3, GLO_HELP[ui.glo], C_GRAY);
}

static void page_name(char *t)
{
    static const char *const PAGE[NPAGES] = {"HOME", "OPERATOR ", "ENVELOPE ", "LFO", "ECHO AND CHORUS", "REVERB", "VOICES", "SETTINGS",
                                             "ARPEGGIO", "CHORDS", "EUCLID", "TURING"};
    char *p = put(t, PAGE[ui.page]);
    if (ui.page == PG_EDIT || ui.page == PG_ENV)
        put(put_n(p, ui.op + 1), fm_is_carrier(cur.algo, ui.op) ? "  CARRIER" : "  MODULATOR");
}
static void draw(uint32_t now)
{
    char t[FM_COACH_MAX + 1u];
    uint32_t i;
    cv_begin(240, 30, C_BLACK);
    if (now < ui.msg_until) {
        cv_text(6, 2, &FONT_T, ui.msg[0], C_WHITE);
        cv_text(6, 15, &FONT_T, ui.msg[1], C_HI);
    } else {
        if (hub.mode) {
            cv_text(6, 7, &FONT_B, hub.mode == HUB_LESSON ? fm_chapter(hub.ch)->title : hub.mode == HUB_MENU ? "LEARNING HUB" : "EAR TRAINER", C_WHITE);
        } else {
            slot_name(set.slot, t);
            cv_text(6, 7, &FONT_B, t, C_GRAY);
            cv_text(44, 7, &FONT_B, cur.name, C_WHITE);
        }
        if (hub.mode >= HUB_TRAIN && hub.tries) {
            put(put_n(t, hub.score), "%");
            cv_text(206 - text_w(&FONT_B, t), 7, &FONT_B, t, hub.pass ? th_target : C_HI);
        } else if (ui.compare || (edited() && !hub.mode)) {
            const char *s = ui.compare ? "A" : "EDITED";
            const int32_t w = text_w(&FONT_T, s) + 6;
            cv_rect(208 - w, 9, w, 13, C_DIM);
            cv_text(211 - w, 10, &FONT_T, s, C_WHITE);
        }
    }
    {
        const int32_t raw = plat_battery_raw(), bars = plat_battery(), pc = clamp(raw > 0 ? (raw - 501) * 100 / 90 : bars * 33, 0, 100);
        if (bars >= 0) {
            frame(214, 10, 20, 11, C_GRAY);
            cv_rect(234, 13, 2, 5, C_GRAY);
            cv_rect(216, 12, 16 * (bars > 3 ? 100 : pc) / 100, 7, C_HI);
        }
    }
    cv_blit(0, 0);
    if (hub.mode == HUB_MENU || ui.saving || ui.page == PG_GLO) {   /* a full page: three bands of 70, the canvas is smaller than the screen */
        for (i = 0; i < 3u; i++) {
            cv_begin(240, 70, C_BLACK);
            cv_oy = -(int32_t)(70u * i);
            if (hub.mode == HUB_MENU)
                draw_hub();
            else if (ui.saving)
                draw_save();
            else
                draw_glo();
            cv_oy = 0;
            cv_blit(0, 30u + 70u * i);
        }
        return;
    }
    cv_begin(240, 14, C_BLACK);
    {
        page_name(t);
        cv_text(6, 1, &FONT_T, t, ui.page == PG_EDIT || ui.page == PG_ENV ? op_col(ui.op) : C_AMB);
        fm_param_text(&cur, P_ALGO, t);
        cv_text(234 - text_w(&FONT_T, t), 1, &FONT_T, t, ui.touched == P_ALGO ? C_WHITE : C_GRAY);
        if (tr_shown(P_ALGO)) {
            const int32_t x = 230 - text_w(&FONT_T, t);
            fm_param_text(&hub.r.target, P_ALGO, t);
            cv_text(x - text_w(&FONT_T, t), 1, &FONT_T, t, th_target);
        }
    }
    cv_blit(0, 30);
    cv_begin(240, PH, C_BLACK);
    if (tr_covered())
        draw_cover();
    else switch (view_now(now)) {
    case V_WIRING: v_wiring(); break;
    case V_HARM: v_harm(); break;
    case V_WAVE: v_wave(); break;
    case V_ENV: v_env(); break;
    case V_LFO: v_lfo(); break;
    case V_ECHO: v_echo(); break;
    case V_ROOM: v_room(); break;
    case V_GEN: v_gen(); break;
    default: v_glide(); break;
    }
    cv_blit(0, 44);
    cv_begin(240, 46, C_BLACK);
    draw_cells();
    cv_blit(0, 120);
    cv_begin(240, 38, C_BLACK);          /* the coach stays until something else is touched */
    const char *say = hub_words(now);    /* a lesson's words, back once you stop turning */
    if (!say && ui.touched != NONE)
        ctl_coach(ui.touched, t);
    coach_lines = wrap(6, 1, 228, &FONT_T, 12, 3, say ? say : ui.touched != NONE ? t : page_says(),
                       say ? th_target : ui.touched != NONE ? C_WHITE : C_GRAY);
    cv_blit(0, 166);
    cv_begin(240, 36, C_BLACK);
    {
        const uint32_t w0 = eng.tap_w;
        uint32_t at = 0;
        int32_t was = 11;
        const float show = tr_covered() ? 0.0f : 2.2f;    /* the trainer's target is for the ears */
        for (i = 0; i < FM_TAP / 2u; i++)  /* it starts where the wave rises through zero, so it stands still */
            if (eng.tap[(w0 + i) % FM_TAP] <= 0.0f && eng.tap[(w0 + i + 1u) % FM_TAP] > 0.0f) {
                at = i;
                break;
            }
        for (i = 0; i < 228u; i++) {
            const int32_t y = 11 - (int32_t)(fm_clampf(eng.tap[(w0 + at + i * 2u) % FM_TAP] * show, -1.0f, 1.0f) * 10.0f);
            cv_line(6 + (int32_t)(i ? i - 1u : 0u), i ? was : y, 6 + (int32_t)i, y, C_HI);
            was = y;
        }
    }
    {
        char *p;
        if (hub.mode) {
            draw_status();
        } else if (sv.want & ~(1u << OBJ_SETTINGS)) {
            cv_text(6, 24, &FONT_T, "KEPT. WRITES WHEN THE SOUND STOPS", th_target);
        } else if (gen.run) {
            gen_text(GEN_MODE, set.gen[GEN_MODE], t);
            p = put(t + len_(t), " PLAYING   ");
            gen_text(GEN_TEMPO, set.gen[GEN_TEMPO], p);
            p = put_n(put(p + len_(p), "   VOICES "), (int32_t)fm_active(&eng));
            put(put_n(put(p, "  CPU "), (int32_t)plat_cpu_pct()), "%");
            cv_text(6, 24, &FONT_T, t, C_HI);
        } else {
            p = put_n(put(set.octave > 0 ? put(t, "OCT +") : put(t, "OCT "), ""), set.octave);
            p = put_n(put(p, "  VEL "), ui.vel);
            p = put_n(put(p, "  VOICES "), (int32_t)fm_active(&eng));
            p = put_n(put(p, "  CPU "), (int32_t)plat_cpu_pct());
            put(p, two_cores && plat_cpu2_on() ? "%  2 CORES" : "%  1 CORE");
            cv_text(6, 24, &FONT_T, t, C_GRAY);
        }
    }
    cv_blit(0, 204);
}
