/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: keys, knobs, buttons, lights. Part of app.c, main loop only. */

static void go(uint8_t page);
static void set_param(int32_t id, int32_t v)     /* the edit, and the engine's copies, a byte at a time */
{
    fm_param_set(&cur, (uint32_t)id, v);
    fm_param_set(&eng.patch, (uint32_t)id, v);
    if (eng.pending_set)
        fm_param_set(&eng.pending, (uint32_t)id, v);
}
static void compare_off(void)
{
    if (!ui.compare)
        return;
    ui.compare = 0;
    cur = ui.keep;
    fm_post_patch(&eng, &cur);
}
static void slot_go(uint32_t s)
{
    ui.compare = 0;
    set.slot = (uint8_t)s;
    slot_patch(s, &stored);
    cur = stored;
    fm_post_patch(&eng, &cur);
    ui.touched = NONE;
    ui.view_until = 0;
    save_ask(OBJ_SETTINGS);
}
static void show(int32_t id)             /* the screen jumps to what this parameter does; the reader says it too */
{
    const uint32_t now = plat_ms();
    char t[FM_COACH_MAX + 40u], v[16], c[FM_COACH_MAX + 1u];
    ui.touched = (int16_t)id;
    ui.touched_at = now;
    ui.view = view_for(id);
    ui.view_until = now + (set.zoom ? 2u * JUMP_MS : JUMP_MS);       /* (large print takes longer to read) */
    ui.z_list = 0;
    if (ann_on()) {
        ctl_text(id, v);
        ctl_coach(id, c);
        put(put(put(put(put(t, ctl_name(id)), " "), v), ". "), c);
        ann_later(t, 0, 350u, now);
    }
}

/* ---- the rhythm generator ---- */
static uint32_t down_[4];                /* the player's notes held down, on any keyboard: a bit each */
static int gen_set(uint32_t k, int32_t v)        /* 1: it changed. Kept, and written once it is all quiet, as everything is */
{
    v = clamp(v, gen_param(k)->lo, gen_param(k)->hi);
    if (v == set.gen[k])
        return 0;
    set.gen[k] = gen_p[k] = (uint8_t)v;
    save_ask(OBJ_SETTINGS);
    ui.redraw = 1;
    return 1;
}
static void gen_stop(void)
{
    if (gen.run)
        ui.redraw = 1;
    gen.run = 0;
}
static void gen_play(void)               /* PLAY: on with the page last shown, or off */
{
    char t[16];
    uint32_t i, n = 0;
    if (gen.run) {
        gen_stop();
        gen_text(GEN_MODE, set.gen[GEN_MODE], t);
        app_say(t, "STOPPED");
        return;
    }
    for (i = 0; i < 128u; i++)           /* what is held becomes its chord, and stops sounding by itself */
        if (down_[i >> 5] >> (i & 31u) & 1u) {
            gen_chord(&gen, (int32_t)i, !n++);
            fm_post_note(&eng, (int32_t)i, 0);
        }
    gen_start(&gen);
    gen_text(GEN_MODE, set.gen[GEN_MODE], t);
    app_say(t, n ? "PLAYING WHAT YOU HOLD" : "PLAYING. TURN THE KNOBS");
}
static void gen_tap(void)                /* SEL + PLAY, in time: the tempo, from the last taps */
{
    static uint32_t at[4], n;
    const uint32_t now = plat_ms();
    uint32_t bpm = 0;
    char t[16];
    if (n && now - at[(n - 1u) % 4u] > 1600u)
        n = 0;                           /* (a new count) */
    at[n++ % 4u] = now;
    if (n > 1u) {
        const uint32_t k = n < 4u ? n : 4u, first = at[(n - k) % 4u];
        bpm = (60000u * (k - 1u) + (now - first) / 2u) / (now - first ? now - first : 1u);
        gen_set(GEN_TEMPO, (int32_t)bpm);
    }
    gen_text(GEN_TEMPO, set.gen[GEN_TEMPO], t);
    app_say(t, bpm ? "SEL + PLAY: KEEP TAPPING" : "SEL + PLAY AGAIN, IN TIME");
}
static void gen_page(void)               /* ARP: its page last shown, then the next, and round */
{
    static const char *const HOW[GEN_MODES] = {"PLAY STARTS IT. HOLD A CHORD", "PLAY STARTS IT. A KEY SETS THE KEY", "PLAY STARTS IT. HOLD A CHORD", "PLAY STARTS IT. A KEY MOVES IT"};
    char t[16];
    if (ui.page >= PG_ARP && !ui.saving)
        gen_set(GEN_MODE, (set.gen[GEN_MODE] + 1) % GEN_MODES);
    go((uint8_t)(PG_ARP + set.gen[GEN_MODE]));
    if (!gen.run) {
        gen_text(GEN_MODE, set.gen[GEN_MODE], t);
        app_say(t, HOW[set.gen[GEN_MODE]]);
    }
}

/* ---- the save page, and settings ---- */
static void save_open(void)
{
    ui.saving = 1;
    ui.slot_to = set.slot >= FM_NFACTORY ? (uint8_t)(set.slot - FM_NFACTORY) : 0u;
    memcpy(ui.name, cur.name, sizeof ui.name);
    ui.name_pos = 0;
}
static void save_store(void)
{
    char t[24];
    patch_t *p = &user[ui.slot_to];
    uint32_t n = PATCH_NAME_LEN - 1u;
    compare_off();
    while (n && (!ui.name[n - 1u] || ui.name[n - 1u] == ' '))
        ui.name[--n] = 0;
    if (!ui.name[0])
        put(ui.name, "MY SOUND");
    memcpy(cur.name, ui.name, sizeof cur.name);
    fm_patch_seal(&cur);
    *p = stored = cur;
    set.slot = (uint8_t)(FM_NFACTORY + ui.slot_to);
    ui.saving = 0;
    save_ask(ui.slot_to < 32u ? OBJ_USER : OBJ_USER2);
    save_ask(OBJ_SETTINGS);
    sv.tell = 1;
    slot_name(set.slot, t);
    put(t + 3, " KEPT");
    app_say(t, fm_quiet(&eng) ? "SAVING" : "WRITES WHEN THE SOUND STOPS");
}
static const uint8_t VEL_OF[VEL_MODES] = {VEL_FIXED, VEL_EVEN, VEL_FULL};      /* from least to most */
static void glo_range(uint32_t g, int32_t *lo, int32_t *hi)
{
    *lo = g == G_TUNE ? -50 : 0;
    *hi = g == G_THEME ? (int32_t)NTHEMES - 1 : g == G_VEL ? VEL_MODES - 1 : g == G_CH ? 16 : g == G_TUNE ? 50 : g == G_CUES ? CUES_MODES - 1 : 1;
}
static int32_t glo_get(uint32_t g)
{
    int32_t i = 0;
    switch (g) {
    case G_THEME: return set.theme % NTHEMES;
    case G_VEL: while (i < VEL_MODES - 1 && VEL_OF[i] != set.vel_mode) i++; return i;
    case G_CH: return set.midi_ch;
    case G_TUNE: return set.tune;
    case G_COMFORT: return set.comfort != 0;
    case G_LOWMO: return set.lowmo != 0;
    case G_ZOOM: return set.zoom != 0;
    default: return set.cues < CUES_MODES ? set.cues : 0;
    }
}
static void glo_put(uint32_t g, int32_t v)
{
    int32_t lo, hi;
    glo_range(g, &lo, &hi);
    v = clamp(v, lo, hi);
    switch (g) {
    case G_THEME: set.theme = (uint8_t)v; theme_set(set.theme); break;
    case G_VEL: set.vel_mode = VEL_OF[v]; break;
    case G_CH: set.midi_ch = (uint8_t)v; break;
    case G_TUNE: set.tune = (int8_t)v; break;
    case G_COMFORT: set.comfort = (uint8_t)v; break;
    case G_LOWMO: set.lowmo = (uint8_t)v; break;
    case G_ZOOM: set.zoom = (uint8_t)v; break;
    default:
        set.cues = (uint8_t)v;
        cue(CUE_DONE);                   /* what they are like */
        break;
    }
    settings_apply();
    save_ask(OBJ_SETTINGS);
    ui.redraw = 1;
}
static void glo_value(uint32_t g, int32_t v, char *t)       /* how a value reads */
{
    static const char *const VEL[VEL_MODES] = {"FIXED", "EVEN", "FULL RANGE"}, *const CU[CUES_MODES] = {"OFF", "MOMENTS", "ALL"};
    switch (g) {
    case G_THEME: put(t, THEMES[(uint32_t)v % NTHEMES].name); break;
    case G_VEL: put(t, VEL[(uint32_t)v % VEL_MODES]); break;
    case G_CH: if (v) put_n(t, v); else put(t, "ALL"); break;
    case G_TUNE: put(put_n(v > 0 ? put(t, "+") : t, v), " CT"); break;
    case G_CUES: put(t, CU[(uint32_t)v % CUES_MODES]); break;
    default: put(t, v ? "ON" : "OFF"); break;
    }
}
static void glo_text(uint32_t g, char *t) { glo_value(g, glo_get(g), t); }
static void glo_turn(int32_t e)
{
    char t[24];
    const int32_t one = e > 0 ? 1 : -1;
    if (ui.glo == G_THEME)               /* round and round */
        glo_put(G_THEME, (glo_get(G_THEME) + one + (int32_t)NTHEMES) % (int32_t)NTHEMES);
    else
        glo_put(ui.glo, glo_get(ui.glo) + (ui.glo == G_CH || ui.glo == G_TUNE ? e : one));
    glo_text(ui.glo, t);
    if (ann_on())
        ann_later(t, 0, 200u, plat_ms());
}

/* ---- knobs ---- */
static void turn(uint32_t enc, int32_t e)
{
    static const char CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+&./";
    const int32_t nch = (int32_t)sizeof CH - 1;
    int32_t id;
    save_touch();
    if (ui.sel_down)
        ui.sel_used = 1;
    ui.redraw = 1;
    if (hub_turn(enc, e))
        return;
    if (ui.saving) {
        if (enc == EN_SELECT) {
            ui.slot_to = (uint8_t)clamp((int32_t)ui.slot_to + e, 0, (int32_t)NUSER - 1);
        } else if (enc == EN_K1) {
            ui.name_pos = (uint8_t)clamp((int32_t)ui.name_pos + e, 0, (int32_t)PATCH_NAME_LEN - 2);
        } else if (enc == EN_K2) {
            int32_t i = 0;
            uint32_t k;
            for (k = 0; k < ui.name_pos; k++)
                if (!ui.name[k])
                    ui.name[k] = ' ';
            while (i < nch && CH[i] != ui.name[ui.name_pos])
                i++;
            ui.name[ui.name_pos] = CH[((i % nch + e) % nch + nch) % nch];
        }
        return;
    }
    if (ui.page == PG_GLO) {
        if (enc == EN_SELECT)
            ui.glo = (uint8_t)clamp((int32_t)ui.glo + e, 0, G_N - 1);
        else if (enc == EN_K1)
            glo_turn(e);
        return;
    }
    if (enc == EN_SELECT) {
        int32_t s = set.slot;
        if (ui.sel_down)                 /* the other bank */
            s = s < (int32_t)FM_NFACTORY ? s + (int32_t)FM_NFACTORY : clamp(s - (int32_t)FM_NFACTORY, 0, (int32_t)FM_NFACTORY - 1);
        else
            s = clamp(s + e, 0, (int32_t)NSLOTS - 1);
        if (s != set.slot)
            slot_go((uint32_t)s);
        if (ann_on())
            ann_later(cur.name, 0, 250u, plat_ms());
        return;
    }
    if (enc == EN_PRESET) {              /* which operator, from anywhere */
        ui.op = (uint8_t)clamp((int32_t)ui.op + (e > 0 ? 1 : -1), 0, (int32_t)FM_OPS - 1);
        ui.touched = NONE;
        ui.view_until = 0;
        return;
    }
    id = enc == EN_ALGO ? (int32_t)P_ALGO : knob_param(enc - EN_K1, ui.sel_down);
    if (id == NONE)
        return;
    if (IS_GEN(id)) {
        const uint32_t k = (uint32_t)(id - GEN_ID);
        gen_set(k, set.gen[k] + (k == GEN_TEMPO ? e : e > 0 ? 1 : -1));
        show(id);
        return;
    }
    if (les_locked(id)) {
        app_say("NOT IN THIS STEP", "FOLLOW THE YELLOW");
        return;
    }
    compare_off();
    {
        const fm_param_t *q = fm_param((uint32_t)id);
        if (q->max - q->min < 8)         /* a switch: one place a click */
            e = e > 0 ? 1 : -1;
        {
            const int32_t was = fm_param_get(&cur, (uint32_t)id), mid = q->min < 0 ? 0 : 64;
            int32_t is;
            set_param(id, was + e);
            is = fm_param_get(&cur, (uint32_t)id);
            if (is == was) {             /* against its end: once, however long you go on */
                if (ui.end_of != id)
                    cue(CUE_END);
                ui.end_of = (int16_t)id;
            } else {
                ui.end_of = NONE;
                if ((id == P_BRIGHT || id == P_MOD_DECAY || (id < P_ALGO && (uint32_t)id % OP_N == OP_FINE)) && ((was < mid && is >= mid) || (was > mid && is <= mid)))
                    cue(CUE_MID);
            }
        }
    }
    show(id);
}

/* ---- buttons ---- */
static void go(uint8_t page)
{
    ui.page = page;
    ui.saving = 0;
    ui.touched = NONE;
    ui.view_until = 0;
    ui.z_list = 0;
}
static void press(uint32_t b, uint32_t held)
{
    const int sh = ui.sel_down;
    save_touch();
    ui.redraw = 1;
    if (sh && b != B_SEL)
        ui.sel_used = 1;
    if (b == B_GLO)
        ui.glo_from = ui.page, ui.glo_at = plat_ms() | 2u;
    if (hub_press(b, sh))
        return;
    switch (b) {
    case B_SEL: ui.sel_down = 1; ui.sel_used = 0; ui.z_list = 1; break;
    case B_HOME:
        if (sh) hub_open();
        else go(PG_HOME);
        break;
    case B_EDIT:
    case B_ENV: {
        const uint8_t pg = b == B_EDIT ? PG_EDIT : PG_ENV;
        if (ui.page == pg && !ui.saving)
            ui.op = (uint8_t)((ui.op + 1u) % FM_OPS);
        go(pg);
        break;
    }
    case B_LFO: go(PG_LFO); break;
    case B_FX:
        if (sh) {                        /* A: the sound as saved; B: your edit */
            if (ui.compare) {
                compare_off();
            } else {
                ui.keep = cur;
                ui.compare = 1;
                cur = stored;
                fm_post_patch(&eng, &cur);
            }
            app_say(ui.compare ? hub.mode ? "A: THE START" : "A: AS SAVED" : "B: YOUR EDIT", "SEL + FX SWITCHES");
        } else {
            go(ui.page == PG_DLY ? PG_REV : PG_DLY);
        }
        break;
    case B_SEQ: go(PG_VOICE); break;
    case B_GLO: go(ui.page == PG_GLO ? PG_HOME : PG_GLO); break;
    case B_SAVE:
        if (sh) {                        /* start from one sine */
            compare_off();
            fm_patch_init(&cur);
            fm_post_patch(&eng, &cur);
            app_say("INIT", "ONE SINE. BUILD FROM HERE");
        } else if (ui.saving) {
            save_store();
        } else {
            save_open();
        }
        break;
    case B_OCTDN:
    case B_OCTUP: {
        char t[8];
        const uint32_t both_ = 1u << B_OCTDN | 1u << B_OCTUP;
        set.octave = (int8_t)((held & both_) == both_ ? 0 : clamp(set.octave + (b == B_OCTUP ? 1 : -1), -3, 3));
        put_n(set.octave > 0 ? put(t, "+") : t, set.octave);
        app_say("OCTAVE", t);
        save_ask(OBJ_SETTINGS);
        break;
    }
    case B_ARP: gen_page(); break;
    case B_PLAY:
        if (sh) gen_tap();
        else gen_play();
        break;
    default: app_say("RECORD", "COMES IN A LATER BUILD"); break;
    }
}

/* ---- keys ---- */
/* a note begun by the player, on the FM-1's keys, a MIDI keyboard or a computer: all of them count alike */
static void played(int32_t note, int32_t vel)
{
    ph_stop();
    ui.note = (int16_t)note;
    ui.vel = (uint8_t)vel;
    hub.played = 1;
}
/* a note of the player's, down or up, from anywhere: to the engine, or while the generator runs, to it */
static void note_in(int32_t note, int32_t vel)
{
    const uint32_t w = (uint32_t)note >> 5 & 3u, bit = 1u << (note & 31);
    const int first = !(down_[0] | down_[1] | down_[2] | down_[3]);
    if (vel)
        down_[w] |= bit;
    else
        down_[w] &= ~bit;
    if (!gen.run) {
        fm_post_note(&eng, note, vel);
        return;
    }
    if (!vel)                            /* its chord stays until the next one, so both hands are free */
        return;
    gen_chord(&gen, note, first);
    if (set.gen[GEN_MODE] == GEN_CHORDS)
        gen_set(GC_KEY, note % 12);
    ui.redraw = 1;
}
static void midi_heard(void)             /* what the interrupt took from a MIDI keyboard */
{
    static uint32_t seen;
    const uint32_t last = midi_last;
    if (last != seen) {
        seen = last;
        played((int32_t)(last >> 8 & 127u), (int32_t)(last & 127u));
    }
    while (mq_r != mq_w) {               /* (posted before it leaves the queue: the interrupt looks at both) */
        note_in(mq_note[mq_r % MQ_LEN], mq_vel[mq_r % MQ_LEN]);
        mq_r++;
    }
}
static void note_send(int32_t note, int32_t vel)
{
    const uint32_t ch = set.midi_ch ? set.midi_ch - 1u : 0u;
    note_in(note, vel);
    plat_midi_send((vel ? 0x09u | (0x90u | ch) << 8 : 0x08u | (0x80u | ch) << 8) | (uint32_t)note << 16 | (uint32_t)vel << 24, TO_USB);
}
static void keys_in(void)
{
    uint32_t k, keys;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        const uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            const int32_t note = clamp(53 + (int32_t)k + 12 * set.octave, 0, 127);
            save_touch();
            ui.held[k] = (int8_t)note;
            played(note, (int32_t)key_vel(touch_sensed(k) ? touch_vel(k) : touch_vel_contact(k)));
            note_send(note, ui.vel);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            save_touch();
            note_send(ui.held[k], 0);
        }
    }
    ui.keys = keys;
}

static void input(void)
{
    static const uint8_t ENC[NE] = {EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4};
    const uint32_t btn = plat_buttons() | remote_btn;
    uint32_t k;
    keys_in();
    midi_heard();
    for (k = 0; k < NB; k++) {
        const uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit)) {
            press(k, btn);
        } else if (!(btn & bit) && (ui.btn & bit)) {
            save_touch();
            if (k == B_SEL) {
                ui.sel_down = 0;
                if (!ui.sel_used && ann_on())
                    ann_say(ui.page == PG_GLO ? G_NAME[ui.glo] : cur.name, 0, ANN_NOW);
            }
            ui.redraw = 1;
        }
    }
    ui.btn = btn;
    for (k = 0; k < NE; k++) {
        const int32_t e = plat_enc(ENC[k]) + remote_enc[ENC[k]];
        remote_enc[ENC[k]] = 0;
        if (e)
            turn(ENC[k], e);
    }
}

static void lights(void)
{
    static const uint8_t B[NPAGES] = {B_HOME, B_EDIT, B_ENV, B_LFO, B_FX, B_FX, B_SEQ, B_GLO, B_ARP, B_ARP, B_ARP, B_ARP};
    uint32_t lit = ui.btn | 1u << B[ui.page];
    if (hub.mode)                        /* what works here: check or next, another or back, listen */
        lit |= hub.mode == HUB_LESSON ? (hub.done ? 1u << B_OCTUP : 0u) | (hub.ph_at ? 1u << B_PLAY : 0u) : hub.mode == HUB_MENU ? 1u << B_OCTUP : 1u << B_OCTUP | 1u << B_OCTDN | (hub.ph_at ? 1u << B_PLAY : 0u);
    else if (ui.saving || edited() || sv.want & ~(1u << OBJ_SETTINGS))
        lit |= 1u << B_SAVE;             /* unsaved, or kept and waiting to be written */
    if (gen.run)
        lit |= 1u << B_PLAY;
    plat_lights(lit, ui.keys, (1u << NB) - 1u, 0, 1);
}
static void speak(void)
{
    char t[80];
    if (ann_on() && ann_where()) {
        put(put(t, APP_NAME ". "), cur.name);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());                  /* (not the frame's clock: a knob turned in this frame is stamped after it) */
}
