/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101 from a computer, live over USB: every control by a name of its own, read, set and described by the firmware
 * itself, so whatever works it (tools/fm101-mcp, by way of web/control/fm.js) can't drift from it. The end of app.c,
 * main loop only. What it does is what a hand at the panel does: the same locks in a lesson, the same live pictures, and
 * a note counts as played wherever it came from. As Subtract 101's app/remote.h, with FM 101's own state.
 *
 * SysEx: F0 7D 46 4D <cmd> .. F7 ("FM"); the answer is cmd | 0x40. A number is two 7-bit bytes, the high one first; a
 * value is sent + 8192. The controls: the patch's (scope 0, numbered as P_*), the settings (scope 1), then
 * the rhythm generator's (scope 2).
 *   01 HELLO                         -> proto, controls:2, slots:2, factory:2, chapters, "version"
 *   02 DESCRIBE i:2                  -> i:2, scope, list, lo:2, hi:2, "key" 0 "LABEL" 0 "choice" 10 "choice" .. (a list)
 *   03 DUMP                          -> every control's value:2, in order
 *   04 SET (i:2 value:2) ..          -> what each became:2 (one that a lesson step locks stays as it was)
 *   05 STATE                         -> see fmr_state
 *   06 ACT action args ..            -> action, 0 done, 1 not now, 2 not understood
 *   07 NAMES from:2                  -> from:2, then each slot's "F01 INIT SINE" 0 .. from there, as many as fit
 *   08 TEXT i:2 value:2              -> value:2, then how the screen writes it 0, the next value's 0 .., as many as fit
 *                                       (a LEVEL reads as a loudness or an index, by the wiring as it is now)
 *   09 SCREEN                        -> what the screen says, in words
 *   0A SAYS                          -> "RATIO x3.50" (the control turned last, empty if none) 0, the words under the knobs 0
 *   7F                               -> not understood: the cmd */
#define FMR_PROTO 1u
#define FMR_MAX 340u                     /* what the FM-1's USB ring takes without a wait */
#define FMR_LOST 12000u                  /* ms with no word from the computer: whatever it held is let go */

static const char *const FMR_OP[OP_N] = {"ratio", "pitch_mode", "fixed_hz", "fine", "level", "velocity", "wave", "attack", "decay", "sustain", "release"};
static const char *const FMR_KEY[P_N - P_ALGO] = {
    "algorithm", "feedback", "lfo.wave", "lfo.target", "lfo.rate", "lfo.depth", "voice.mono", "voice.glide", "delay.time",
    "delay.mix", "reverb.size", "reverb.mix", "chorus", "output", "brightness", "mod_decay"};
static const char *const FMR_SET[G_N] = {"settings.theme", "settings.key_velocity", "settings.midi_channel", "settings.tune",
                                         "settings.ear_comfort", "settings.low_motion", "settings.zoom", "settings.sound_cues"};
static const char *const FMR_GEN[GEN_NP] = {
    "rhythm.generator", "rhythm.tempo", "arp.pattern", "arp.rate", "arp.octaves", "arp.gate", "chords.progression", "chords.voicing",
    "chords.rhythm", "chords.key", "euclid.steps", "euclid.hits", "euclid.rotate", "euclid.rate", "turing.length", "turing.change",
    "turing.range", "turing.rate"};
#define FMR_G0 (P_N + G_N)               /* the generator's come after the settings (scope 2) */
#define FMR_N (FMR_G0 + GEN_NP)
static uint32_t fmr_heard, fmr_down[4];  /* when it last spoke; the notes it holds, a bit each */

static void fmr_range(uint32_t i, int32_t *lo, int32_t *hi)
{
    if (i < P_N)
        *lo = fm_param(i)->min, *hi = fm_param(i)->max;
    else if (i >= FMR_G0)
        ctl_range((int32_t)(i - FMR_G0) + GEN_ID, lo, hi);
    else
        glo_range(i - P_N, lo, hi);
}
static int fmr_list(uint32_t i)          /* its values have names */
{
    int32_t lo, hi;
    fmr_range(i, &lo, &hi);
    return hi - lo < 8;
}
static int32_t fmr_get(uint32_t i) { return i < P_N ? fm_param_get(&cur, i) : i < FMR_G0 ? glo_get(i - P_N) : set.gen[i - FMR_G0]; }
static void fmr_text(uint32_t i, int32_t v, char *t)       /* t: 24 bytes */
{
    patch_t p;
    if (i >= FMR_G0) {
        gen_text(i - FMR_G0, v, t);
        return;
    }
    if (i >= P_N) {
        glo_value(i - P_N, v, t);
        return;
    }
    p = cur;
    fm_param_set(&p, i, v);
    fm_param_text(&p, i, t);
}
static void fmr_set(uint32_t i, int32_t v)
{
    int32_t lo, hi;
    fmr_range(i, &lo, &hi);
    v = clamp(v, lo, hi);
    if (i >= FMR_G0) {
        const uint32_t k = i - FMR_G0;
        if (!gen_set(k, v) || hub.mode)
            return;
        if (k == GEN_MODE && ui.page >= PG_ARP)
            go((uint8_t)(PG_ARP + v));   /* (the page shows the one that plays) */
        else if (k == GEN_MODE || k == GEN_TEMPO || (uint32_t)set.gen[GEN_MODE] == (k < GC_PROG ? 0u : k < GE_STEPS ? 1u : k < GT_LEN ? 2u : 3u))
            show((int32_t)k + GEN_ID);
        return;
    }
    if (i >= P_N) {
        if (v != glo_get(i - P_N))
            glo_put(i - P_N, v);
        return;
    }
    if (hub.mode == HUB_MENU || les_locked((int32_t)i))
        return;                          /* (as a knob there: it turns nothing) */
    if (hub.ph_at && !hub.ph_part)
        ph_stop();
    compare_off();
    if (v == fm_param_get(&cur, i))
        return;
    set_param((int32_t)i, v);
    show((int32_t)i);                    /* the picture jumps to it, and the words say what it did */
}

static uint8_t fmr_out[FMR_MAX + 24u];
static uint32_t fmr_n;
static void fmr_begin(uint32_t cmd)
{
    static const uint8_t H[4] = {0xF0, 0x7D, 0x46, 0x4D};
    memcpy(fmr_out, H, 4);
    fmr_out[4] = (uint8_t)(cmd | 0x40u);
    fmr_n = 5;
}
static void fmr_1(uint32_t v) { if (fmr_n < FMR_MAX) fmr_out[fmr_n++] = (uint8_t)(v & 0x7Fu); }
static void fmr_2(uint32_t v) { fmr_1(v >> 7); fmr_1(v); }
static void fmr_v(int32_t v) { fmr_2((uint32_t)(v + 8192)); }
static void fmr_s(const char *s) { while (*s) fmr_1((uint8_t)*s++); }
static uint32_t fmr_in2(const uint8_t *p) { return (uint32_t)p[0] << 7 | p[1]; }

/* STATE: slot:2, flags, page, operator (0 .. 2), hub mode (HUB_*), the menu's row, chapter, step (each from 0), tries,
 * match %, voices, CPU %, octave + 64, the patch's name 0, the message's two lines (0 after each).
 * flags: 1 edited, 2 comparing (A), 4 the save page open, 8 this step done, or this round over, 16 a phrase playing,
 * 32 both cores at work, 64 something saved and not yet written. Then (from 0.5) the generator: 1 running, its notes
 * begun since the start:2 */
static void fmr_state(void)
{
    const int over = hub.mode == HUB_LESSON ? hub.done : hub.mode == HUB_TRAIN && hub.reveal;
    fmr_2(set.slot);
    fmr_1((edited() ? 1u : 0u) | (ui.compare ? 2u : 0u) | (ui.saving ? 4u : 0u) | (over ? 8u : 0u) | (hub.ph_at ? 16u : 0u)
          | (two_cores && plat_cpu2_on() ? 32u : 0u) | (sv.want ? 64u : 0u));
    fmr_1(ui.page);
    fmr_1(ui.op);
    fmr_1(hub.mode);
    fmr_1(hub.item);
    fmr_1(hub.mode == HUB_TRAIN ? hub.tier : hub.ch);
    fmr_1(hub.step);
    fmr_1(hub.tries);
    fmr_1(hub.score);
    fmr_1(fm_active(&eng));
    fmr_1((uint32_t)plat_cpu_pct());
    fmr_1((uint32_t)(set.octave + 64));
    fmr_s(cur.name);
    fmr_1(0);
    if (plat_ms() < ui.msg_until) {
        fmr_s(ui.msg[0]);
        fmr_1(0);
        fmr_s(ui.msg[1]);
    } else {
        fmr_1(0);
    }
    fmr_1(0);
    fmr_1(gen.run ? 1u : 0u);
    fmr_2(gen.notes & 0x3FFFu);
}

/* the screen, in words: the same things in the same order as draw() puts them there */
static void fmr_screen(void)
{
    static const char *const KNOB[4] = {"K1 ", "K2 ", "K3 ", "K4 "};
    const uint32_t now = plat_ms();
    char t[FM_COACH_MAX + 1u];
    const char *say;
    uint32_t i;
    int32_t id;
    if (now < ui.msg_until && ui.msg[0][0]) {
        fmr_s(ui.msg[0]);
        fmr_s(ui.msg[1][0] ? ": " : "");
        fmr_s(ui.msg[1]);
        fmr_s(". ");
    }
    if (hub.mode == HUB_MENU) {
        fmr_s("LEARNING HUB. ");
        if (hub.item < FM_CHAPTERS) {
            uint32_t n = 0;
            for (i = 0; i < fm_chapter(hub.item)->n; i++)
                n += set.learnt[hub.item] >> i & 1u;
            put(put_n(put(t, "LESSON "), hub.item + 1), ": ");
            fmr_s(t);
            fmr_s(fm_chapter(hub.item)->title);
            fmr_s(". ");
            fmr_s(fm_chapter(hub.item)->about);
            put(put_n(put(put_n(put(t, " STEPS DONE: "), (int32_t)n), " OF "), fm_chapter(hub.item)->n), ". ");
        } else {
            put(put_n(put(put(put(t, "EAR TRAINER: "), TIER[hub.item - FM_CHAPTERS]), ". STARS: "), set.stars[hub.item - FM_CHAPTERS]), ". ");
        }
        fmr_s(t);
        fmr_s("SELECT PICK, OCT+ START, HOME LEAVE.");
        return;
    }
    if (ui.saving) {
        slot_name(FM_NFACTORY + ui.slot_to, t);
        fmr_s("KEEP THIS SOUND AS ");
        fmr_s(t);
        fmr_s(". THERE NOW: ");
        fmr_s(user[ui.slot_to].name);
        fmr_s(". NAME: ");
        fmr_s(ui.name);
        fmr_s(". SELECT: which place. KNOB 1: which letter. KNOB 2: change it. SAVE again keeps it, HOME leaves.");
        return;
    }
    if (ui.page == PG_GLO) {
        fmr_s("SETTINGS. ");
        for (i = 0; i < G_N; i++) {
            fmr_s(i == ui.glo ? "> " : "");
            fmr_s(G_NAME[i]);
            fmr_1(' ');
            glo_text(i, t);
            fmr_s(t);
            fmr_s(". ");
        }
        fmr_s(GLO_HELP[ui.glo]);
        return;
    }
    if (hub.mode) {
        fmr_s(hub.mode == HUB_LESSON ? fm_chapter(hub.ch)->title : "EAR TRAINER");
    } else {
        slot_name(set.slot, t);
        fmr_s(t);
        fmr_1(' ');
        fmr_s(cur.name);
        fmr_s(ui.compare ? ", A" : edited() ? ", EDITED" : "");
    }
    fmr_s(". ");
    page_name(t);
    fmr_s(t);
    fmr_s(". ");
    fm_param_text(&cur, P_ALGO, t);
    fmr_s(t);
    if (tr_shown(P_ALGO)) {
        fm_param_text(&hub.r.target, P_ALGO, t);
        fmr_s(" (TARGET ");
        fmr_s(t);
        fmr_1(')');
    }
    fmr_s(". ");
    for (i = 0; i < 4u; i++) {
        id = knob_param(i, ui.sel_down);
        if (id == NONE)
            continue;
        fmr_s(KNOB[i]);
        fmr_s(ctl_name(id));
        fmr_1(' ');
        ctl_text(id, t);
        fmr_s(t);
        if (tr_shown(id)) {
            fm_param_text(&hub.r.target, (uint32_t)id, t);
            fmr_s(" (TARGET ");
            fmr_s(t);
            fmr_1(')');
        }
        fmr_s(". ");
    }
    say = hub_words(now);
    if (!say && ui.touched != NONE) {
        ctl_coach(ui.touched, t);
        say = t;
    }
    if (gen.run) {
        char b[16];
        gen_text(GEN_TEMPO, set.gen[GEN_TEMPO], b);
        fmr_s("PLAYING AT ");
        fmr_s(b);
        fmr_s(". ");
    }
    fmr_s(say ? say : page_says());
    if (hub.mode == HUB_LESSON) {
        put(put_n(put(put_n(put(t, " STEP "), hub.step + 1), " OF "), fm_chapter(hub.ch)->n), ". ");
        fmr_s(t);
        (void)les_status_text(t);
        fmr_s(t);
    }
}

static void fmr_says(void)               /* the live teacher alone, for a page that shows its own knobs */
{
    char t[FM_COACH_MAX + 1u];
    const char *say = hub_words(plat_ms());
    if (!say && ui.touched != NONE) {
        fmr_s(ctl_name(ui.touched));
        fmr_1(' ');
        ctl_text(ui.touched, t);
        fmr_s(t);
        ctl_coach(ui.touched, t);
        say = t;
    }
    fmr_1(0);
    fmr_s(say ? say : page_says());
    fmr_1(0);
}

static void fmr_note(int32_t note, int32_t vel)
{
    const uint32_t bit = 1u << (note & 31);
    if (vel) {
        played(note, vel);
        fmr_down[note >> 5 & 3] |= bit;
    } else {
        fmr_down[note >> 5 & 3] &= ~bit;
    }
    note_in(note, vel);                  /* (not sent back to the computer it came from) */
}
static void fmr_tick(uint32_t now)       /* a computer that went away with a button or a note down lets go of it */
{
    uint32_t i;
    if ((int32_t)(now - fmr_heard) < (int32_t)FMR_LOST)      /* (signed: a word stamped just after now is recent, not 49 days old) */
        return;
    remote_btn = 0;
    for (i = 0; i < 128u; i++)
        if (fmr_down[i >> 5] >> (i & 31u) & 1u)
            fmr_note((int32_t)i, 0);
}

enum { FMR_LOAD = 1, FMR_SAVE, FMR_NOTE, FMR_PANIC, FMR_BUTTON, FMR_TURN };
/* what isn't a value. 0: done; 1: not now; 2: not understood */
static uint32_t fmr_act(uint32_t act, const uint8_t *p, uint32_t n)
{
    uint32_t i;
    save_touch();
    switch (act) {
    case FMR_LOAD:                       /* slot:2 (F01 is 0) */
        if (n < 2u || fmr_in2(p) >= NSLOTS) return 2;
        if (ui.saving || hub.mode) return 1;
        slot_go(fmr_in2(p));
        return 0;
    case FMR_SAVE:                       /* user slot 0 .. 63, name ..: SAVE pressed twice (no name: as it is) */
        if (n < 1u || p[0] >= NUSER) return 2;
        if (sv.held || hub.mode) return 1;
        compare_off();
        save_open();
        ui.slot_to = p[0];
        if (n > 1u) {
            memset(ui.name, 0, sizeof ui.name);
            for (i = 0; i + 1u < n && i < PATCH_NAME_LEN - 1u; i++) {
                const char c = (char)(p[i + 1u] >= 'a' && p[i + 1u] <= 'z' ? p[i + 1u] - 32u : p[i + 1u]);
                ui.name[i] = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '&' || c == '.' || c == '/' ? c : ' ';
            }
        }
        save_store();
        return 0;
    case FMR_NOTE:                       /* note, velocity (0 lets go) */
        if (n < 2u) return 2;
        fmr_note(p[0], p[1]);
        return 0;
    case FMR_PANIC:
        memset(fmr_down, 0, sizeof fmr_down);
        app_panic();
        return 0;
    case FMR_BUTTON:                     /* button (plat.h B_*), 1 down, 0 up: as on the panel */
        if (n < 2u || p[0] >= NB) return 2;
        remote_btn = p[1] ? remote_btn | 1u << p[0] : remote_btn & ~(1u << p[0]);
        return 0;
    case FMR_TURN:                       /* encoder (plat.h EN_*), clicks + 64 */
        if (n < 2u || p[0] >= NE) return 2;
        remote_enc[p[0]] += (int32_t)p[1] - 64;
        return 0;
    default: return 2;
    }
}

int app_sysex(const uint8_t *p, uint32_t n)
{
    uint32_t i, at, cmd;
    int32_t lo, hi, v;
    char t[24];
    if (n < 4u || p[0] != 0x7Du || p[1] != 0x46u || p[2] != 0x4Du)
        return 0;
    cmd = p[3];
    p += 4, n -= 4u;
    fmr_heard = plat_ms();
    fmr_begin(cmd);
    if (cmd == 1u) {
        fmr_1(FMR_PROTO);
        fmr_2(FMR_N);
        fmr_2(NSLOTS);
        fmr_2(FM_NFACTORY);
        fmr_1(FM_CHAPTERS);
        fmr_s(APP_VERSION);
    } else if (cmd == 2u && n == 2u && fmr_in2(p) < FMR_N) {
        i = fmr_in2(p);
        fmr_range(i, &lo, &hi);
        fmr_2(i);
        fmr_1(i < P_N ? 0u : i < FMR_G0 ? 1u : 2u);
        fmr_1(fmr_list(i) ? 1u : 0u);
        fmr_v(lo);
        fmr_v(hi);
        if (i < P_ALGO) {
            put(put_n(put(t, "op"), (int32_t)(i / OP_N) + 1), ".");
            fmr_s(t);
        }
        fmr_s(i < P_ALGO ? FMR_OP[i % OP_N] : i < P_N ? FMR_KEY[i - P_ALGO] : i < FMR_G0 ? FMR_SET[i - P_N] : FMR_GEN[i - FMR_G0]);
        fmr_1(0);
        if (i < P_ALGO) {
            put(put_n(put(t, "OP "), (int32_t)(i / OP_N) + 1), " ");
            fmr_s(t);
        }
        fmr_s(i < P_N ? fm_param(i)->name : i < FMR_G0 ? G_NAME[i - P_N] : gen_param(i - FMR_G0)->name);
        fmr_1(0);
        if (fmr_list(i))
            for (v = lo; v <= hi; v++) {
                fmr_text(i, v, t);
                if (v > lo)
                    fmr_1(10);
                fmr_s(t);
            }
    } else if (cmd == 3u) {
        for (i = 0; i < FMR_N; i++)
            fmr_v(fmr_get(i));
    } else if (cmd == 4u && n >= 4u && n % 4u == 0u) {
        save_touch();
        for (at = 0; at < n; at += 4u) {
            i = fmr_in2(p + at);
            if (i >= FMR_N) {
                fmr_2(0);
                continue;
            }
            fmr_set(i, (int32_t)fmr_in2(p + at + 2u) - 8192);
            fmr_v(fmr_get(i));
        }
    } else if (cmd == 5u) {
        fmr_state();
    } else if (cmd == 6u && n >= 1u) {
        fmr_1(p[0]);
        fmr_1(fmr_act(p[0], p + 1, n - 1u));
        ui.redraw = 1;
    } else if (cmd == 7u && n == 2u) {
        fmr_2(fmr_in2(p));
        for (i = fmr_in2(p); i < NSLOTS; i++) {
            patch_t q;
            slot_name(i, t);
            slot_patch(i, &q);
            if (fmr_n + 4u + len_(q.name) + 1u > FMR_MAX)
                break;
            fmr_s(t);
            fmr_1(' ');
            fmr_s(q.name);
            fmr_1(0);
        }
    } else if (cmd == 8u && n == 4u && fmr_in2(p) < FMR_N) {
        i = fmr_in2(p);
        fmr_range(i, &lo, &hi);
        v = clamp((int32_t)fmr_in2(p + 2) - 8192, lo, hi);
        fmr_v(v);
        for (; v <= hi; v++) {
            fmr_text(i, v, t);
            if (fmr_n + len_(t) + 1u > FMR_MAX)
                break;
            fmr_s(t);
            fmr_1(0);
        }
    } else if (cmd == 9u) {
        fmr_screen();
    } else if (cmd == 10u) {
        fmr_says();
    } else {
        fmr_begin(0x3F);
        fmr_1(cmd);
    }
    fmr_out[fmr_n++] = 0xF7;
    (void)plat_sysex_send(fmr_out, fmr_n);
    return 1;
}
