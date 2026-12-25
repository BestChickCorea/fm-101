/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the lessons on the panel (what they say and teach: dsp/fm_lessons.c). Part of app.c, main loop only.
 * The words under the knobs say what to do. While a knob turns, the coach speaks there instead, as it always does; when
 * you stop, the words come back; when the step is done, they say what you just heard. Only the step's own knob turns
 * the sound, so nothing else can explain what you hear. Pages, keys and SEL + FX always work. */
#define HIT_MS 450u                      /* on the target this long: done, not just passing by */

static const fm_step_t *les(void) { return &fm_chapter(hub.ch)->s[hub.step]; }
static int les_by_ear(void) { return les()->type == LS_FIX && !hub.done; }
static int les_locked(int32_t id)        /* 1: this step leaves that alone */
{
    return hub.mode == HUB_LESSON && les()->type == LS_TARGET && id != les()->to.p;
}
static const char *hub_words(uint32_t now)       /* what stands under the knobs instead of the coach, or 0 */
{
    if (!hub.mode || (ui.touched != NONE && (hub.mode != HUB_LESSON || now < ui.view_until)))
        return 0;
    return hub.text;
}
static void les_words(const char *lead)
{
    char t[24];
    const fm_step_t *s = les();
    put(hub.text, hub.done ? s->done : s->text);
    if (!lead) {
        put_n(put(put_n(put(t, "STEP "), hub.step + 1), " OF "), fm_chapter(hub.ch)->n);
        lead = t;
    }
    hub_say(lead, hub.text);
}
static void les_start(uint32_t ch, uint32_t step)
{
    const fm_step_t *s;
    uint32_t i;
    ph_stop();
    hub.mode = HUB_LESSON;
    hub.ch = (uint8_t)ch;
    hub.step = (uint8_t)step;
    hub.played = hub.done = hub.tries = hub.reveal = hub.pass = hub.score = 0;
    hub.hit_at = 0;
    s = les();
    fm_lesson_state(ch, step, &hub.r.start, &hub.r.target);
    hub.r.tier = 2;
    hub.r.mask = s->type == LS_TARGET ? 1ull << s->to.p : 0u;
    if (s->type == LS_FIX)
        for (i = 0; i < P_N; i++)
            if (fm_param_get(&hub.r.start, i) != fm_param_get(&hub.r.target, i))
                hub.r.mask |= 1ull << i;
    hub.ph_one = !hub.r.mask;
    tr_load(&hub.r.start);
    ui.op = s->op;
    go(s->page);
    ui.msg_until = 0;
    les_words(0);
}
static void les_done(void)
{
    hub.done = 1;
    hub.reveal = 1;
    if (!(set.learnt[hub.ch] >> hub.step & 1u)) {
        set.learnt[hub.ch] |= (uint8_t)(1u << hub.step);
        save_ask(OBJ_SETTINGS);          /* (written when it is quiet, as everything is) */
    }
    ui.touched = NONE;                   /* the words now say what was heard */
    ui.redraw = 1;
    if (les()->type != LS_LOOK) {
        les_words("YES.");
        cue(les()->type == LS_FIX ? CUE_STAR : CUE_DONE);
    }
}
static void les_next(void)
{
    if (les()->type == LS_LOOK && !hub.done)
        les_done();                      /* read and played: that is all it asks */
    if (hub.step + 1u < fm_chapter(hub.ch)->n) {
        les_start(hub.ch, hub.step + 1u);
        return;
    }
    hub.item = (uint8_t)(hub.ch + 1u);   /* the menu, on the next chapter */
    {
        const int all = les_all(hub.ch);
        hub_menu();
        if (all)
            app_say("CHAPTER DONE", "OCT+: THE NEXT ONE");
    }
}
static int les_on_target(void)
{
    const fm_step_t *s = les();
    const int32_t d = fm_param_get(&cur, s->to.p) - s->to.v, k = fm_lesson_slack(s->to.p);
    return !ui.compare && d <= k && d >= -k;
}
static void les_tick(uint32_t now)
{
    const fm_step_t *s;
    int hit = 0;
    if (hub.mode != HUB_LESSON || hub.done)
        return;
    s = les();
    if (s->type == LS_TARGET) {
        if (!les_on_target())
            hub.hit_at = 0;
        else if (!hub.hit_at)
            hub.hit_at = now | 1u;
        else
            hit = (int32_t)(now - hub.hit_at) >= (int32_t)HIT_MS;
    } else if (s->type == LS_DO) {
        hit = s->act == DO_KEY ? hub.played : s->act == DO_EDIT ? ui.page == PG_EDIT : s->act == DO_OP3 ? ui.op == 2u : ui.compare;
    }
    if (hit)
        les_done();
}
static void les_check(void)              /* a sound to mend, by ear: as many tries as it takes, and help after three */
{
    char t[24];
    ph_stop();
    compare_off();
    hub.score = (uint8_t)fm_ear_score(&cur, &hub.r);
    hub.tries++;
    if (hub.score >= FM_EAR_PASS) {
        les_done();
        flash_msg("MENDED!", "", 1600u);
        return;
    }
    cue(CUE_MISS);
    put(put_n(put(t, "MATCH "), hub.score), "%");
    ui.touched = NONE;
    fm_ear_hint(&cur, &hub.r, hub.text);
    if (hub.tries >= 3u && !hub.reveal) {
        hub.reveal = 1;
        tr_goto(fm_ear_worst(&cur, &hub.r));
        flash_msg(t, "THE YELLOW SHOWS YOU NOW", 2200u);
    } else {
        flash_msg(t, "LISTEN AGAIN WITH PLAY", 2200u);
    }
    hub_say(ui.msg[0], hub.text);
}
static int les_press(uint32_t b, int sh)         /* 1: taken; the rest is as in the trainer */
{
    switch (b) {
    case B_OCTUP:
        if (les_by_ear() && !sh) les_check();
        else les_next();
        return 1;
    case B_OCTDN:
        les_start(hub.ch, hub.step ? hub.step - 1u : 0u);
        return 1;
    case B_PLAY:
        if (!sh)
            return 0;
        ui.touched = NONE;
        les_words(0);
        return 1;
    case B_SAVE:
        if (!sh)
            return 0;
        les_start(hub.ch, hub.step);
        app_say("FROM THE START", "THE SAME STEP");
        return 1;
    default: return 0;
    }
}
static uint16_t les_status_text(char *t)         /* what can be done now, and its colour */
{
    static const char *const PG[] = {"HOME", "EDIT", "ENV", "LFO", "FX", "FX TWICE", "SEQ"};
    const fm_step_t *s = les();
    /* the step's knob is on another page, or another operator's */
    const int away = s->type == LS_TARGET && !hub.done && s->to.p != P_ALGO && (ui.page != s->page || (s->to.p < P_ALGO && ui.op != s->to.p / OP_N));
    if (hub.done) {
        put(t, "OCT+ NEXT   OCT- BACK");
        return th_target;
    }
    if (hub.ph_at) {
        put(t, hub.ph_part ? "NOW YOURS" : "THE TARGET");
        return hub.ph_part ? C_HI : th_target;
    }
    if (away) {
        char *p = put(put(t, "IT IS ON "), PG[s->page]);
        if (s->to.p < P_ALGO)
            put_n(put(p, ", OPERATOR "), s->to.p / OP_N + 1);
        return th_target;
    }
    put(t, s->type == LS_LOOK ? "OCT+ NEXT   OCT- BACK" : s->type == LS_FIX ? "PLAY LISTEN   OCT+ CHECK" : "PLAY LISTEN   OCT+ SKIP");
    return C_GRAY;
}
static void les_status(void)
{
    char t[48];
    const uint16_t col = les_status_text(t);
    cv_text(6, 24, &FONT_T, t, col);
    put_n(put(put_n(put(t, "STEP "), hub.step + 1), "/"), fm_chapter(hub.ch)->n);
    cv_text(234 - text_w(&FONT_T, t), 24, &FONT_T, t, C_WHITE);
}

#ifdef PLAT_HOST
/* the tests' walk: every step of every chapter, done with the knobs and buttons a player has, on the page the step opens.
 * Returns the steps that couldn't be done (each is printed) */
static int les_walk(void)
{
    static const uint8_t KN[4] = {EN_K1, EN_K2, EN_K3, EN_K4};
    int bad = 0;
    uint32_t c, s, i;
    cv_begin(240, 38, C_BLACK);
    for (c = 0; c < FM_CHAPTERS; c++)
        for (s = 0; s < fm_chapter(c)->n; s++) {
            const fm_step_t *t = &fm_chapter(c)->s[s];
            const char *why = 0;
            uint32_t now = 1000u;
            les_start(c, s);
            if (wrap(6, 1, 228, &FONT_T, 12, 3, t->text, C_WHITE) > 3u || wrap(6, 1, 228, &FONT_T, 12, 3, t->done, C_WHITE) > 3u)
                why = "its words don't fit";
            if (text_w(&FONT_B, fm_chapter(c)->title) > 200 || text_w(&FONT_S, fm_chapter(c)->title) > 140)
                why = "its title doesn't fit";
            les_tick(now);
            if (hub.done)
                why = "done before it began";
            if (t->type == LS_TARGET) {
                uint32_t enc = 99u;
                int sh = 0, k;
                if (t->to.p == P_ALGO)
                    enc = EN_ALGO;
                for (k = 0; k < 2 && enc == 99u; k++)
                    for (i = 0; i < 4u; i++)
                        if (knob_param(i, k) == (int32_t)t->to.p)
                            enc = KN[i], sh = k;
                if (enc == 99u) {
                    why = "no knob here turns it";
                } else {
                    ui.sel_down = (uint8_t)sh;
                    for (i = 0; i < 300u && fm_param_get(&cur, t->to.p) != t->to.v; i++)
                        turn(enc, fm_param_get(&cur, t->to.p) < t->to.v ? 1 : -1);
                    turn(enc == EN_K1 ? EN_K2 : EN_K1, 1);           /* another knob: locked, so nothing changes */
                    ui.sel_down = 0;
                    les_tick(now += 10u);
                    les_tick(now += HIT_MS + 10u);
                }
            } else if (t->type == LS_DO) {
                if (t->act == DO_KEY) played(60, 100);
                else if (t->act == DO_EDIT) press(B_EDIT, 0);
                else if (t->act == DO_OP3) turn(EN_PRESET, 1), turn(EN_PRESET, 1);
                else turn(EN_K1, 5), ui.sel_down = 1, press(B_FX, 0), ui.sel_down = 0;
                les_tick(now += 10u);
            } else if (t->type == LS_FIX) {
                press(B_OCTUP, 0);
                if (hub.done || !hub.tries)
                    why = "a miss passed";
                for (i = 0; i < 40u && fm_ear_score(&cur, &hub.r) < 100u; i++) {
                    const int32_t w = fm_ear_worst(&cur, &hub.r);
                    if (w < 0 || les_locked(w))
                        break;
                    set_param(w, fm_param_get(&hub.r.target, (uint32_t)w));
                }
                press(B_OCTUP, 0);
            } else {
                les_done();
            }
            if (!hub.done && !why)
                why = "it can't be finished";
            if (why) {
                printf("  lesson %u.%u: %s\n", c + 1u, s + 1u, why);
                bad++;
            }
        }
    return bad;
}
#endif
