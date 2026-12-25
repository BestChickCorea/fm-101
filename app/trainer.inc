/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the Learning Hub's menu and the Ear Trainer. Part of app.c, main loop only.
 *   a round   a sound is dealt; it plays, then yours does. Rebuild it on the normal pages
 *   PLAY      the target, then yours       OCT+  check (three tries)       OCT-  another sound
 * While the target plays, the pictures and the scope are covered: the ears do the work. A miss says how the two differ;
 * after three, or a star, the target is shown on every knob and in the pictures. */

static int les_by_ear(void);
static void les_start(uint32_t ch, uint32_t step);
static int les_press(uint32_t b, int sh);
static void les_status(void);

static const char *const TIER[FM_EAR_TIERS] = {"ONE THING", "TWO OR THREE", "WHOLE SOUND"};

/* a phrase that shows an FM sound off: one note held long enough to hear it change, then three short ones */
static const struct { uint16_t on, off; int8_t d; } PHR[] = {{60, 1260, 0}, {1340, 1470, 7}, {1520, 1650, 12}, {1700, 1880, 0}};
#define PHR_N (sizeof PHR / sizeof PHR[0])
#define PHR_PART 2700u

static void flash_msg(const char *a, const char *b, uint32_t ms)     /* the header's two lines, not spoken */
{
    put(ui.msg[0], a);
    put(ui.msg[1], b);
    ui.msg_until = plat_ms() + ms;
    ui.redraw = 1;
}
static void hub_say(const char *a, const char *b)                    /* spoken in full, over anything else */
{
    char t[200];
    if (ann_on()) {
        put(put(put(t, a), " "), b);
        ann_say(t, 0, ANN_NOW);
    }
}
/* the target may be seen: a trainer round that is over, or a lesson step that isn't by ear */
static int hub_open_target(void)
{
    return (hub.mode == HUB_TRAIN && hub.reveal) || (hub.mode == HUB_LESSON && (hub.reveal || !les_by_ear()));
}
static int tr_shown(int32_t id)          /* the round is over, and this is one of the things it changed */
{
    return hub_open_target() && id >= 0 && id < (int32_t)P_N && hub.r.mask >> id & 1u && id != (int32_t)P_GAIN
           && !(id < (int32_t)P_ALGO && (uint32_t)id % OP_N == OP_VEL)      /* (not heard in the phrase, not scored) */
           && fm_param_get(&hub.r.target, (uint32_t)id) != fm_param_get(&cur, (uint32_t)id);
}

/* ---- the phrase ---- */
static void ph_stop(void)
{
    if (!hub.ph_at)
        return;
    hub.ph_at = 0;
    fm_hush(&eng);
    fm_post_patch(&eng, &cur);
    ui.redraw = 1;
}
static void ph_start(void)
{
    compare_off();
    hub.ph_at = plat_ms() | 1u;
    hub.ph_done = 0;
    hub.ph_part = hub.ph_one;            /* (nothing to compare with: yours alone) */
    if (hub.ph_one)
        hub.ph_at -= PHR_PART;
    phrase_on = 1;
    fm_hush(&eng);
    fm_post_patch(&eng, hub.ph_one ? &cur : &hub.r.target);
    ui.redraw = 1;
}
static void ph_tick(uint32_t now)
{
    const int32_t base = hub.mode == HUB_TRAIN && hub.tier == 2u && hub.r.target.category == CAT_BASS ? 36 : 60;
    uint32_t i;
    int32_t t;                           /* signed: PLAY pressed in this frame, after now was read, begins just ahead of it */
    if (!hub.ph_at)
        return;
    t = (int32_t)(now - hub.ph_at);
    if (!hub.ph_part && t >= (int32_t)PHR_PART) {  /* the same on yours */
        hub.ph_part = 1;
        hub.ph_done = 0;
        fm_hush(&eng);
        fm_post_patch(&eng, &cur);
        ui.redraw = 1;
    }
    if (hub.ph_part)
        t -= (int32_t)PHR_PART;
    for (i = 0; i < PHR_N; i++) {
        const uint32_t on = 1u << (2u * i), off = 2u << (2u * i);
        if (!(hub.ph_done & on) && t >= (int32_t)PHR[i].on) {
            hub.ph_done |= on;
            ui.note = (int16_t)(base + PHR[i].d);
            fm_post_note(&eng, ui.note, 100);
        }
        if (!(hub.ph_done & off) && t >= (int32_t)PHR[i].off) {
            hub.ph_done |= off;
            fm_post_note(&eng, base + PHR[i].d, 0);
        }
    }
    if (hub.ph_part && t >= (int32_t)PHR_PART) {
        hub.ph_at = 0;
        ui.redraw = 1;
    }
}
static int tr_covered(void) { return hub.mode >= HUB_TRAIN && hub.ph_at && !hub.ph_part && !hub_open_target(); }

/* ---- rounds ---- */
static void tr_load(const patch_t *p)    /* a sound to begin from: also what SEL + FX compares with */
{
    ui.compare = 0;
    cur = stored = *p;
    fm_post_patch(&eng, &cur);
    ui.touched = NONE;
    ui.view_until = 0;
}
static void tr_deal(void)
{
    ph_stop();
    fm_ear_deal(&hub.r, hub.tier, &hub.rng);
    hub.tries = hub.reveal = hub.pass = hub.score = hub.ph_one = 0;
    put(hub.text, fm_ear_clue(&hub.r));
    tr_load(&hub.r.start);
    ui.op = 0;
    go(PG_HOME);
    ui.msg_until = 0;
    hub_say(TIER[hub.tier], hub.text);
    ph_start();
}
static void tr_goto(int32_t id)          /* the page and operator a parameter lives on */
{
    uint8_t pg = PG_HOME;
    if (id < 0)
        return;
    if (id < (int32_t)P_ALGO) {
        const uint32_t k = (uint32_t)id % OP_N;
        ui.op = (uint8_t)((uint32_t)id / OP_N);
        pg = k >= OP_A ? PG_ENV : PG_EDIT;
    } else if (id >= (int32_t)P_LFO_WAVE && id <= (int32_t)P_LFO_DEPTH) pg = PG_LFO;
    else if (id == (int32_t)P_MONO || id == (int32_t)P_GLIDE) pg = PG_VOICE;
    else if (id == (int32_t)P_DLY_TIME || id == (int32_t)P_DLY_MIX || id == (int32_t)P_CHORUS) pg = PG_DLY;
    else if (id == (int32_t)P_REV_SIZE || id == (int32_t)P_REV_MIX) pg = PG_REV;
    go(pg);
}
static void tr_answer(void)              /* the target in words: what it was, and why it sounds that way */
{
    int32_t id = fm_ear_worst(&cur, &hub.r);
    char *d = hub.text, v[16], c[FM_COACH_MAX + 1u];
    uint32_t i;
    if (hub.tier == 2u) {
        slot_name(hub.r.factory, v);
        d = put(put(put(put(put(d, "It was "), v), " "), hub.r.target.name), ". Its values are in yellow. PLAY compares them again.");
        return;
    }
    for (i = 0; id < 0 && i < P_N; i++)  /* matched in full: talk about the first thing the round changed */
        if (hub.r.mask >> i & 1u)
            id = (int32_t)i;
    d = put(d, "It was ");
    if (id < (int32_t)P_ALGO)
        d = put(put_n(put(d, "OP "), id / (int32_t)OP_N + 1), " ");
    fm_param_text(&hub.r.target, (uint32_t)id, v);
    fm_coach(&hub.r.target, (uint32_t)id, c);
    put(put(put(put(put(d, fm_param((uint32_t)id)->name), " "), v), ". "), c);
}
static void tr_check(void)
{
    char t[24];
    const int32_t off = fm_ear_worst(&cur, &hub.r);
    ph_stop();
    compare_off();
    hub.score = (uint8_t)fm_ear_score(&cur, &hub.r);
    hub.tries++;
    put(put_n(put(t, "MATCH "), hub.score), "%");
    ui.touched = NONE;                   /* the words belong to the answer now */
    ui.view_until = 0;
    cue(hub.score >= FM_EAR_PASS ? CUE_STAR : CUE_MISS);
    if (hub.score >= FM_EAR_PASS) {
        hub.pass = hub.reveal = 1;
        if (set.stars[hub.tier] < 250u) {
            set.stars[hub.tier]++;
            save_ask(OBJ_SETTINGS);      /* (written once it is quiet, as everything is) */
        }
        tr_answer();
        flash_msg(t, "A STAR!", 2200u);
        hub_say("A STAR.", hub.text);
    } else if (hub.tries >= 3u) {
        hub.reveal = 1;
        tr_answer();
        tr_goto(off);
        flash_msg(t, "HERE IS THE TARGET", 2200u);
        hub_say(ui.msg[0], hub.text);
    } else {
        fm_ear_hint(&cur, &hub.r, hub.text);
        flash_msg(t, hub.tries == 1u ? "TWO TRIES LEFT" : "ONE TRY LEFT", 2200u);
        hub_say(ui.msg[0], hub.text);
    }
}

/* ---- the Hub ---- */
static int les_all(uint32_t c) { return set.learnt[c] == (1u << fm_chapter(c)->n) - 1u; }
static void hub_item_text(char *d)
{
    if (hub.item < FM_CHAPTERS)
        put(put(put(d, fm_chapter(hub.item)->title), ". "), fm_chapter(hub.item)->about);
    else
        put(put(d, "EAR TRAINER: "), TIER[hub.item - FM_CHAPTERS]);
}
static void hub_open(void)
{
    if (hub.mode)
        return;
    gen_stop();                          /* (the Hub plays its own) */
    compare_off();
    hub.keep = cur;
    hub.keep_stored = stored;
    hub.mode = HUB_MENU;
    for (hub.item = 0; hub.item < FM_CHAPTERS && les_all(hub.item); hub.item++)
        ;                                /* the first lesson not finished; after the last, the Ear Trainer */
    go(PG_HOME);
    app_say("LEARNING HUB", "SELECT: PICK  OCT+: START");
}
static void hub_menu(void)
{
    ph_stop();
    hub.mode = HUB_MENU;
    ui.compare = 0;
    go(PG_HOME);
    app_say("LEARNING HUB", "SELECT: PICK  OCT+: START");
}
static void hub_close(void)              /* the sound from before comes back, with its edits */
{
    if (!hub.mode)
        return;
    ph_stop();
    hub.mode = HUB_OFF;
    ui.compare = 0;
    cur = hub.keep;
    stored = hub.keep_stored;
    fm_post_patch(&eng, &cur);
    go(PG_HOME);
    app_say("LEARNING HUB", "CLOSED");
}
static int hub_turn(uint32_t enc, int32_t e)     /* 1: taken */
{
    if (hub.mode == HUB_MENU) {
        if (enc == EN_SELECT) {
            const uint8_t was = hub.item;
            char t[72];
            hub.item = (uint8_t)clamp((int32_t)hub.item + e, 0, (int32_t)HUB_ITEMS - 1);
            hub_item_text(t);
            if (was != hub.item)
                hub_say(t, "");
        }
        return 1;
    }
    if (hub.mode >= HUB_TRAIN) {
        if (enc == EN_SELECT) {
            app_say("SELECT WAITS", "HOME GOES BACK TO THE HUB");
            return 1;
        }
        if (hub.ph_at && enc != EN_PRESET && !hub.ph_part)
            ph_stop();                   /* you've begun: hear yours, not the target */
    }
    return 0;
}
static int hub_press(uint32_t b, int sh)         /* 1: taken */
{
    if (!hub.mode || b == B_SEL)
        return 0;
    if (hub.mode == HUB_MENU) {
        if (b == B_SAVE && sh) {         /* the lessons from the start again: asked twice */
            const uint32_t now = plat_ms();
            if (!hub.clear_at || now - hub.clear_at > 4000u) {
                hub.clear_at = now | 1u;
                flash_msg("CLEAR ALL SQUARES AND STARS?", "SEL + SAVE AGAIN: YES", 4000u);
                hub_say("CLEAR ALL SQUARES AND STARS?", "SEL and SAVE again for yes.");
            } else {
                hub.clear_at = 0;
                memset(set.learnt, 0, sizeof set.learnt);
                memset(set.stars, 0, sizeof set.stars);
                save_ask(OBJ_SETTINGS);
                hub.item = 0;
                cue(CUE_DONE);
                app_say("CLEARED", "THE LESSONS START AGAIN");
            }
            return 1;
        }
        hub.clear_at = 0;
        if (b == B_HOME) {
            hub_close();
        } else if (b == B_OCTUP || b == B_PLAY) {
            if (hub.item < FM_CHAPTERS) {
                uint32_t s = 0;
                if (!les_all(hub.item))  /* on from the first step not done */
                    while (set.learnt[hub.item] >> s & 1u)
                        s++;
                les_start(hub.item, s);
                return 1;
            }
            hub.mode = HUB_TRAIN;
            hub.tier = (uint8_t)(hub.item - FM_CHAPTERS);
            hub.rng ^= plat_ms() * 2654435761u + 1u;
            tr_deal();
        }
        return 1;
    }
    if (hub.mode == HUB_LESSON && les_press(b, sh))
        return 1;
    switch (b) {
    case B_HOME:
        if (ui.page == PG_HOME) hub_menu();
        else go(PG_HOME);
        return 1;
    case B_OCTUP:
        if (hub.reveal) tr_deal();
        else tr_check();
        return 1;
    case B_OCTDN: tr_deal(); return 1;
    case B_PLAY:
        if (sh) hub_say(TIER[hub.tier], hub.text), ui.touched = NONE;        /* the clue again */
        else if (hub.ph_at) ph_stop();
        else ph_start();
        return 1;
    case B_SAVE:
        if (sh) {
            tr_load(&hub.r.start);
            app_say("FROM THE START", "THE SAME ROUND");
        } else {
            app_say("SAVE WAITS", "HOME GOES BACK TO THE HUB");
        }
        return 1;
    case B_GLO: case B_ARP: case B_REC: app_say("NOT HERE", "HOME GOES BACK TO THE HUB"); return 1;
    default: return 0;                   /* the pages, and SEL + FX, as always */
    }
}

/* ---- the screen ---- */
static const char *hub_about(uint32_t item)
{
    static const char *const WHAT[FM_EAR_TIERS] = {"By ear: one change from a simple sound.", "By ear: two or three changes, from one part of the synth.",
                                                   "By ear: a factory sound from one plain sine."};
    return item < FM_CHAPTERS ? fm_chapter(item)->about : WHAT[item - FM_CHAPTERS];
}
static void draw_hub(void)               /* the menu: a full page, drawn in bands as the settings are */
{
    const uint32_t rows = 7u, top = hub.item < 3u ? 0u : hub.item > HUB_ITEMS - 4u ? HUB_ITEMS - rows : hub.item - 3u;
    uint32_t i, k, n;
    char t[20];
    for (i = 0; i < rows; i++) {
        const uint32_t it = top + i;
        const int32_t y = 2 + (int32_t)i * 22;
        const int on = it == hub.item;
        if (on)
            cv_rect(2, y - 1, 232, 21, C_LINE);
        if (it < FM_CHAPTERS) {
            put_n(t, (int32_t)it + 1);
            cv_text(8, y + 1, &FONT_S, t, on ? C_HI : C_GRAY);
            cv_text(30, y + 1, &FONT_S, fm_chapter(it)->title, on ? C_WHITE : C_GRAY);
            n = fm_chapter(it)->n;       /* a square for each step */
            for (k = 0; k < n; k++)
                cv_rect(228 - (int32_t)(n - k) * 7, y + 7, 5, 5, set.learnt[it] >> k & 1u ? th_target : C_DIM);
        } else {
            k = it - FM_CHAPTERS;
            cv_text(8, y + 1, &FONT_S, "EAR", on ? C_HI : C_MOD);
            cv_text(40, y + 1, &FONT_S, TIER[k], on ? C_WHITE : C_GRAY);
            put(put_n(t, set.stars[k]), set.stars[k] == 1u ? " STAR" : " STARS");
            cv_text(228 - text_w(&FONT_S, t), y + 1, &FONT_S, t, set.stars[k] ? th_target : C_GRAY);
        }
    }
    cv_rect(235, 2, 2, 152, C_LINE);
    cv_rect(235, 2 + (int32_t)(top * 152u / HUB_ITEMS), 2, (int32_t)(rows * 152u / HUB_ITEMS), C_GRAY);
    wrap(8, 162, 224, &FONT_T, 12, 2, hub_about(hub.item), C_WHITE);
    cv_text(8, 190, &FONT_T, "SELECT PICK   OCT+ START   HOME LEAVE", C_GRAY);
}
static void draw_cover(void)             /* over the pictures while the target plays */
{
    const uint32_t t = (plat_ms() - hub.ph_at) / (set.lowmo ? 1000u : 120u);
    uint32_t i;
    cv_text(120 - text_w(&FONT_B, "LISTEN") / 2, 14, &FONT_B, "LISTEN", th_target);
    for (i = 0; i < 9u; i++) {           /* (a beat, not the sound's shape: that would give it away) */
        const int32_t h = 4 + (int32_t)((i * 5u + t * 3u) % 7u) * 3;
        cv_rect(76 + (int32_t)i * 10, 66 - h, 6, h, C_DIM);
    }
}
static void draw_status(void)            /* the trainer's line in place of the page's algorithm and the footer */
{
    char t[40];
    if (hub.mode == HUB_LESSON) {
        les_status();
        return;
    }
    if (hub.reveal)
        cv_text(6, 24, &FONT_T, "OCT+ NEXT SOUND   PLAY COMPARE", th_target);
    else if (hub.ph_at)
        cv_text(6, 24, &FONT_T, hub.ph_part ? "NOW YOURS" : "THE TARGET", hub.ph_part ? C_HI : th_target);
    else
        cv_text(6, 24, &FONT_T, "PLAY LISTEN   OCT+ CHECK   OCT- NEW", C_GRAY);
    put(put_n(put(t, "TRY "), clamp((int32_t)hub.tries + (hub.reveal ? 0 : 1), 1, 3)), "/3");
    cv_text(234 - text_w(&FONT_T, t), 24, &FONT_T, t, C_WHITE);
}
