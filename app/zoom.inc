/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: Zoom, the same synth in large print (GLO held, or the setting). Part of app.c, main loop only.
 * One thing at a time: the knob turned last, with its value and what it is doing, for as long as it takes to read; or the
 * page's four knobs (SEL brings them back); or a lesson's words. No pictures: they are the page without Zoom. */
#define Z_H 210                          /* under the header */
typedef struct { const felucca_font_t *f; int32_t lh; } z_face_t;
static const z_face_t Z_FACE[] = {{&FONT_M, 25}, {&FONT_S, 18}, {&FONT_XS, 14}, {&FONT_T, 12}};
#define Z_FACES (sizeof Z_FACE / sizeof Z_FACE[0])

static uint32_t z_fit(int32_t w, int32_t h, const char *s)       /* the largest face these words fit in */
{
    uint32_t k = 0;
    while (k < Z_FACES - 1u && (int32_t)wrap(0, 0, w, Z_FACE[k].f, Z_FACE[k].lh, 0, s, 0) * Z_FACE[k].lh > h)
        k++;
    return k;
}
static void z_words(int32_t y, int32_t h, const char *s, uint16_t col)
{
    const z_face_t *z = &Z_FACE[z_fit(228, h, s)];
    (void)wrap(6, y, 228, z->f, z->lh, (uint32_t)(h / z->lh), s, col);
}
static void z_line(int32_t x, int32_t y, int32_t w, uint32_t face, const char *s, uint16_t col, int right)   /* one line, smaller if it must be */
{
    while (face < Z_FACES - 1u && text_w(Z_FACE[face].f, s) > w)
        face++;
    cv_text(right ? x + w - text_w(Z_FACE[face].f, s) : x, y, Z_FACE[face].f, s, col);
}
static int z_busy(void) { return hub.mode || gen.run || (sv.want & ~(1u << OBJ_SETTINGS)); }  /* the last line has something to say */
static void z_status(void)               /* the last line: what can be done, or what is going on */
{
    char t[48], *p;
    uint16_t col = C_GRAY;
    t[0] = 0;
    if (hub.mode == HUB_LESSON) {
        col = les_status_text(t);
    } else if (hub.mode == HUB_TRAIN) {
        put(t, hub.reveal ? "OCT+ NEXT   PLAY COMPARE" : hub.ph_at ? hub.ph_part ? "NOW YOURS" : "THE TARGET" : "PLAY LISTEN   OCT+ CHECK");
        col = hub.reveal || hub.ph_at ? th_target : C_GRAY;
    } else if (sv.want & ~(1u << OBJ_SETTINGS)) {
        put(t, "WRITES WHEN IT IS QUIET"), col = th_target;
    } else if (gen.run) {
        gen_text(GEN_MODE, set.gen[GEN_MODE], t);
        p = put(t + len_(t), " PLAYING  ");
        gen_text(GEN_TEMPO, set.gen[GEN_TEMPO], p);
        col = C_HI;
    }
    z_line(6, Z_H - 19, 228, 1, t, col, 0);
}
static int z_target(int32_t id, char *t)                /* the value a lesson's step or a finished round asks for */
{
    if (tr_shown(id)) {
        fm_param_text(&hub.r.target, (uint32_t)id, t);
        return 1 + fm_param_get(&hub.r.target, (uint32_t)id);
    }
    if (hub.mode == HUB_LESSON && les()->type == LS_TARGET && !hub.done && id == les()->to.p) {
        patch_t q = cur;
        fm_param_set(&q, (uint32_t)id, les()->to.v);
        fm_param_text(&q, (uint32_t)id, t);
        return 1 + les()->to.v;
    }
    return 0;                            /* (a value + 1: every one that is asked for is 0 or more, or FINE's) */
}
static int z_has_target(int32_t id) { return !IS_GEN(id) && (tr_shown(id) || (hub.mode == HUB_LESSON && les()->type == LS_TARGET && !hub.done && id == les()->to.p)); }
static void z_knob(int32_t id)           /* the knob turned last */
{
    char t[FM_COACH_MAX + 1u], v[24];
    int32_t lo, hi, y = 100;
    ctl_range(id, &lo, &hi);
    z_line(6, 18, 228, 0, ctl_name(id), id < P_ALGO ? op_col((uint32_t)id / OP_N) : C_HI, 0);
    ctl_text(id, t);
    if (text_w(&FONT_L, t) <= 228)
        cv_text(6, 44, &FONT_L, t, C_WHITE);
    else
        z_line(6, 50, 228, 0, t, C_WHITE, 0);
    cv_rect(6, 84, 228, 10, C_LINE);
    cv_rect(6, 84, 4 + (ctl_get(id) - lo) * 224 / (hi - lo), 10, C_HI);
    if (z_has_target(id)) {
        const int32_t to = z_target(id, v) - 1;
        cv_rect(4 + (to - lo) * 224 / (hi - lo), 81, 6, 16, th_target);
        put(put(t, "TARGET "), v);
        z_line(6, 100, 228, 1, t, th_target, 0);
        y = 122;
    }
    ctl_coach(id, t);
    z_words(y, Z_H - (z_busy() ? 22 : 2) - y, t, C_WHITE);
}
static void z_list(void)                 /* the page's four knobs; with SEL held, what they are then */
{
    uint32_t i;
    char t[40];
    for (i = 0; i < 4u; i++) {
        const int32_t id = knob_param(i, ui.sel_down), y = 24 + (int32_t)i * 40;
        const char n[2] = {(char)('1' + i), 0};
        if (i)
            cv_rect(6, y - 5, 228, 1, C_LINE);
        cv_text(6, y + 6, &FONT_S, n, C_GRAY);
        if (id == NONE)
            continue;
        ctl_text(id, t);
        z_line(130, y, 104, 0, t, C_WHITE, 1);
        z_line(22, y + (z_has_target(id) ? -2 : 6), 106, 1, ctl_name(id), id < P_ALGO ? op_col((uint32_t)id / OP_N) : C_HI, 0);
        if (z_has_target(id)) {
            char v[24];
            (void)z_target(id, v);
            z_line(22, y + 16, 106, 1, v, th_target, 0);
        }
    }
}
static void z_menu(void)
{
    const uint32_t rows = 4u, top = hub.item < 2u ? 0u : hub.item > HUB_ITEMS - 3u ? HUB_ITEMS - rows : hub.item - 1u;
    uint32_t i, k, n;
    char t[24];
    for (i = 0; i < rows; i++) {
        const uint32_t it = top + i;
        const int32_t y = 2 + (int32_t)i * 28;
        const int on = it == hub.item;
        if (on)
            cv_rect(0, y - 2, 240, 27, C_DIM);
        if (it < FM_CHAPTERS) {
            for (n = 0, k = 0; k < fm_chapter(it)->n; k++)
                n += set.learnt[it] >> k & 1u;
            put_n(put(put_n(t, (int32_t)n), "/"), fm_chapter(it)->n);
            z_line(6, y + 2, 180, 0, fm_chapter(it)->title, on ? C_WHITE : C_GRAY, 0);
        } else {
            put(put_n(t, set.stars[it - FM_CHAPTERS]), "*");
            z_line(6, y + 2, 180, 0, TIER[it - FM_CHAPTERS], on ? C_WHITE : C_GRAY, 0);
        }
        z_line(190, y + 4, 44, 1, t, on ? th_target : C_GRAY, 1);
    }
    z_words(118, 70, hub_about(hub.item), C_WHITE);
    z_line(6, Z_H - 19, 228, 1, "OCT+ START   HOME LEAVE", C_GRAY, 0);
}
static void z_save(void)
{
    char t[24];
    uint32_t i;
    slot_name(FM_NFACTORY + ui.slot_to, put(t, "KEEP AS "));
    z_line(6, 0, 228, 0, t, C_HI, 0);
    z_line(6, 28, 228, 1, user[ui.slot_to].name, C_GRAY, 0);
    for (i = 0; i < PATCH_NAME_LEN - 1u; i++) {
        const int32_t x = 6 + (int32_t)i * 21;
        const char c[2] = {ui.name[i] ? ui.name[i] : ' ', 0};
        cv_rect(x, 52, 19, 34, i == ui.name_pos ? C_DIM : C_LINE);
        cv_text(x + (19 - text_w(&FONT_M, c)) / 2, 56, &FONT_M, c, C_WHITE);
        if (i == ui.name_pos)
            cv_rect(x, 88, 19, 4, C_HI);
    }
    z_words(100, 108, "SELECT the place. KNOB 1 which letter, KNOB 2 changes it. SAVE keeps it, HOME leaves.", C_WHITE);
}
static void z_glo(void)
{
    char t[24];
    put_n(put(put_n(put(t, "SETTING "), ui.glo + 1), " OF "), G_N);
    z_line(6, 0, 228, 1, t, C_GRAY, 0);
    z_line(6, 22, 228, 0, G_NAME[ui.glo], C_HI, 0);
    glo_text(ui.glo, t);
    if (text_w(&FONT_L, t) <= 228)
        cv_text(6, 48, &FONT_L, t, C_WHITE);
    else
        z_line(6, 54, 228, 0, t, C_WHITE, 0);
    z_words(90, 96, GLO_HELP[ui.glo], C_WHITE);
    z_line(6, Z_H - 19, 228, 1, "SELECT WHICH   KNOB 1 CHANGE", C_GRAY, 0);
}
static void z_body(uint32_t now)
{
    char t[32];
    const char *say = hub_words(now);
    if (hub.mode == HUB_MENU) { z_menu(); return; }
    if (ui.saving) { z_save(); return; }
    if (ui.page == PG_GLO) { z_glo(); return; }
    if (tr_covered()) {
        cv_text(120 - text_w(&FONT_L, "LISTEN") / 2, 70, &FONT_L, "LISTEN", th_target);
        z_status();
        return;
    }
    if (hub.mode == HUB_LESSON)
        put_n(put(put_n(put(t, "STEP "), hub.step + 1), " OF "), fm_chapter(hub.ch)->n);
    else
        page_name(t);
    z_line(6, 0, 150, 1, t, C_GRAY, 0);
    fm_param_text(&cur, P_ALGO, t);
    z_line(160, 0, 74, 1, t, tr_shown(P_ALGO) ? th_target : C_GRAY, 1);
    if (say && !ui.z_list)
        z_words(22, Z_H - 44, say, hub.done ? th_target : C_WHITE);
    else if (ui.touched != NONE && !ui.z_list)
        z_knob(ui.touched);
    else
        z_list();
    z_status();
}
static void z_draw(uint32_t now)
{
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        cv_begin(240, 70, C_BLACK);
        cv_oy = -(int32_t)(70u * i);
        z_body(now);
        cv_oy = 0;
        cv_blit(0, 30u + 70u * i);
    }
}
static void z_set(int on)
{
    set.zoom = (uint8_t)(on != 0);
    ui.z_list = 0;
    save_ask(OBJ_SETTINGS);
    cue(CUE_ZOOM);
    app_say(on ? "ZOOM ON" : "ZOOM OFF", on ? "LARGE PRINT" : "THE PICTURES ARE BACK");
}
/* GLO held: Zoom on or off, and back to the page it was pressed on */
#define Z_HOLD_MS 1200u
static void z_hold(uint32_t now)
{
    if (!(ui.btn >> B_GLO & 1u)) {
        ui.glo_at = 0;
    } else if (ui.glo_at > 1u && (int32_t)(now - ui.glo_at) >= (int32_t)Z_HOLD_MS) {
        ui.glo_at = 1u;                  /* once a press */
        if (ui.page != ui.glo_from)
            go(ui.glo_from);
        z_set(!set.zoom);
    }
}
#ifdef PLAT_HOST
/* the tests: everything there is to read, in the room Zoom gives it: how much needs a face smaller than FONT_S */
static int z_small(int which)
{
    uint32_t i, k, a, lv, o;
    int bad = 0;
    char t[FM_COACH_MAX + 1u];
    cv_begin(240, 70, C_BLACK);
    if (which == 0) {                    /* the coach, with a target's line over it too */
        for (i = 0; i < P_N; i++)
            for (a = 0; a < FM_ALGOS; a++)
                for (lv = 0; lv < 2u; lv++) {
                    int32_t v;
                    for (v = fm_param(i)->min; v <= fm_param(i)->max; v++) {
                        patch_t p;
                        fm_patch_init(&p);
                        p.algo = (uint8_t)a, p.lfo_depth = p.delay_mix = p.reverb_mix = lv ? 50 : 0;
                        for (o = 0; o < FM_OPS; o++)
                            p.op[o].level = lv ? 90 : 0, p.op[o].s = 60, p.op[o].fixed = i < P_ALGO && i % OP_N == OP_HZ;
                        fm_param_set(&p, i, v);
                        fm_coach(&p, i, t);
                        bad += z_fit(228, Z_H - 22 - 100, t) > 1u || z_fit(228, Z_H - 22 - 122, t) > 2u;
                    }
                }
        return bad;
    }
    for (i = 0; i < FM_CHAPTERS; i++) {
        bad += z_fit(228, 70, fm_chapter(i)->about) > 1u;
        for (k = 0; k < fm_chapter(i)->n; k++)
            bad += (z_fit(228, Z_H - 44, fm_chapter(i)->s[k].text) > 1u) + (z_fit(228, Z_H - 44, fm_chapter(i)->s[k].done) > 1u);
    }
    for (i = 0; i < G_N; i++)
        bad += z_fit(228, 96, GLO_HELP[i]) > 1u;
    return bad;
}
#endif
