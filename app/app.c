/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the app. Part of fm1-base's unity build, after the platform (gfx.c and announce.c are in scope).
 *   app.c       the sound on both cores, what is stored, the saver, start-up
 *   panel.inc   keys, knobs, buttons, lights
 *   screen.inc  the pictures: each knob turned brings up the one that shows what it does
 *   trainer.inc the Learning Hub: its menu and the Ear Trainer
 *   lessons.inc the 15 lessons
 *   dsp/        the engine, the teacher, the Ear Trainer, the lessons and the rhythm generator, apart from the FM-1
 *   remote.inc  the controls over USB, for a computer */
#include <stddef.h>
#include "fastmath.h"
#include "fm_engine.h"
#include "fm_coach.h"
#include "fm_ear.h"
#include "fm_lessons.h"
#include "fm_gen.h"
#include "glo_words.h"

_Static_assert(APP_BLOCK == FM_BLOCK, "one block");
#define SR 44117.647f
#define NUSER 64u
#define NSLOTS (FM_NFACTORY + NUSER)

/* ------------------------------------------------------------------ sound --- */
static PLAT_POOL fm_mem_t mem;
static PLAT_POOL fm_t eng;
static gen_t gen;                        /* the rhythm generator: its clock runs in the render */
static uint8_t gen_p[GEN_NP];            /* its settings, as the render reads them (set.gen) */
static volatile uint8_t two_cores, midi_ch_in;

/* Notes from a MIDI keyboard. They sound at once, from the interrupt, and the main loop is told, because a lesson, a
 * picture or a playing phrase must take them exactly as it takes the FM-1's own keys (played(), panel.inc). While a phrase
 * plays they go by way of the main loop, so that it can put the phrase out before they start; while the rhythm generator
 * runs too, which takes them for its chord. */
#define MQ_LEN 64u
static volatile uint32_t midi_last;      /* the last note begun: a count << 16, its note << 8, its velocity */
static volatile uint8_t phrase_on, mq_w, mq_r;
static uint8_t mq_note[MQ_LEN], mq_vel[MQ_LEN];
static void midi_note(uint32_t note, uint32_t vel)      /* the audio interrupt */
{
    if (vel)
        midi_last = ((midi_last >> 16) + 1u) << 16 | note << 8 | vel;
    if ((phrase_on || gen.run || mq_w != mq_r || eng.q_w != eng.q_r) && (uint8_t)(mq_w - mq_r) < MQ_LEN) {
        mq_note[mq_w % MQ_LEN] = (uint8_t)note;  /* (and while any wait, so none passes another) */
        mq_vel[mq_w % MQ_LEN] = (uint8_t)vel;
        mq_w++;
        return;
    }
    if (vel)
        fm_note_on(&eng, (int32_t)note, (int32_t)vel);
    else
        fm_note_off(&eng, (int32_t)note);
}

#include "cue.inc"

static void cpu1_job(uint32_t what)      /* core 1: its voices, or the reverb's right side */
{
    if (what)
        fm_reverb(&eng, 1);
    else
        fm_voices(&eng, 1);
}
static void both(uint32_t what)
{
    const int handed = two_cores && plat_cpu2_run(cpu1_job, what);
    if (what)
        fm_reverb(&eng, 0);
    else
        fm_voices(&eng, 0);
    if (!handed || plat_cpu2_wait() != 0)
        cpu1_job(what);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)      /* the audio interrupt, core 0 */
{
    static float now;
    const float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;
    uint32_t pkt, i, done;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        const uint32_t st = (pkt >> 8) & 0xFFu, a = (pkt >> 16) & 127u, b = (pkt >> 24) & 127u, ch = midi_ch_in;
        if (st < 0x80u || st >= 0xF0u || (ch && (st & 15u) != ch - 1u))
            continue;
        if ((st & 0xF0u) == 0x90u)
            midi_note(a, b);
        else if ((st & 0xF0u) == 0x80u)
            midi_note(a, 0);
        else if ((st & 0xF0u) == 0xB0u && (a == 120u || a == 123u))
            fm_all_off(&eng);
    }
    for (done = 0; done + FM_BLOCK <= n; done += FM_BLOCK) {
        gen_audio(&gen, &eng, gen_p, FM_BLOCK);
        fm_begin(&eng);
        both(0);
        if (fm_mix(&eng))
            both(1);
        fm_end(&eng);
        cue_mix(eng.l, eng.r, FM_BLOCK);
        for (i = 0; i < FM_BLOCK; i++) {
            now += (gain - now) * 0.004f;            /* MASTER glides */
            lr[2u * (done + i)] = (int32_t)(eng.l[i] * now);
            lr[2u * (done + i) + 1u] = (int32_t)(eng.r[i] * now);
        }
    }
}
void app_panic(void) { gen.run = 0; fm_panic(&eng); }
void app_overload(void) { eng.shed = 1; }

/* ----------------------------------------------------------------- stored --- */
#define SET_MAGIC 0x53304D46u            /* "FM0S" */
typedef struct {
    uint32_t magic;
    uint8_t version, slot, theme, midi_ch;
    int8_t tune, octave;
    uint8_t vel_mode, comfort, lowmo;    /* vel_mode: VEL_* */
    uint8_t stars[FM_EAR_TIERS];         /* the Ear Trainer's, a tier each */
    uint8_t rsv0;
    uint8_t learnt[FM_CHAPTERS];         /* a bit for each step done */
    /* ---- version 2, from 0.5: what version 1 had is above, unmoved ---- */
    uint8_t gen[GEN_NP];                 /* the rhythm generator's */
    uint8_t bank;                        /* the factory bank's size when this was written (0: 16), as slot counts past it */
    uint8_t zoom;                        /* large print (from 0.8; 0 before it) */
    uint8_t cues;                        /* sound cues, CUES_* (from 0.8) */
    uint8_t rsv1[3];
} settings_t;
#define SET_V1_SIZE 32u
_Static_assert(sizeof(settings_t) == 56u, "settings");
_Static_assert(offsetof(settings_t, gen) == SET_V1_SIZE, "version 1's settings are where they were");
_Static_assert(32u * sizeof(patch_t) <= PLAT_STORE_MAX, "a bank fits an object");
static settings_t set;

/* The FM-1's keys are switches: how hard one is pressed is only estimated, from its contact (base/lib/sense.c), and the
 * estimate leaps to its ends. EVEN keeps soft and firm apart but closes the range up, so a light tap still speaks and
 * no key startles. FULL is the estimate as it comes. MIDI's own velocity is never touched. */
enum { VEL_EVEN, VEL_FIXED, VEL_FULL, VEL_MODES };
static uint32_t key_vel(uint32_t raw)
{
    if (!raw || set.vel_mode == VEL_FIXED)
        return 100u;                     /* (0: this press gave no reading) */
    return set.vel_mode == VEL_FULL ? raw : 52u + raw * 60u / 127u;
}
static patch_t user[NUSER];
static patch_t cur, stored;              /* the edit, and the slot as saved */

static void slot_patch(uint32_t slot, patch_t *p)
{
    if (slot < FM_NFACTORY)
        fm_patch_factory(slot, p);
    else
        *p = user[(slot - FM_NFACTORY) % NUSER];
}
static void user_load(uint32_t half)
{
    const uint32_t obj = half ? OBJ_USER2 : OBJ_USER;
    uint32_t i;
    const int n = plat_store_load(obj, &user[32u * half], 32u * sizeof user[0]);
    for (i = 32u * half; i < 32u * half + 32u; i++)
        if (n != (int)(32u * sizeof user[0]) || !fm_patch_valid(&user[i]))
            fm_patch_init(&user[i]);
}
static void storage_load(void)
{
    int n;
    memset(&set, 0, sizeof set);
    n = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
    if (!((n == (int)sizeof set && set.version == 2u) || (n == (int)SET_V1_SIZE && set.version == 1u)) || set.magic != SET_MAGIC || set.slot >= (set.bank ? set.bank : 16u) + NUSER || set.bank > FM_NFACTORY
        || set.vel_mode >= VEL_MODES || set.midi_ch > 16u || set.tune < -50 || set.tune > 50 || set.octave < -3 || set.octave > 3) {
        memset(&set, 0, sizeof set);
        set.magic = SET_MAGIC;
        set.slot = 1;                    /* the electric piano: it answers to touch at once */
    }
    if (set.version != 2u || !gen_valid(set.gen))    /* new, or from before 0.5: the rest is kept as it is */
        gen_defaults(set.gen);
    set.version = 2;
    if (set.slot >= (set.bank ? set.bank : 16u))     /* a place of yours: the factory bank has grown under it */
        set.slot = (uint8_t)(set.slot + FM_NFACTORY - (set.bank ? set.bank : 16u));
    set.bank = FM_NFACTORY;
    user_load(0);
    user_load(1);
}

/* the computer at the panel (remote.inc): buttons it holds, and turns the next input() takes */
static uint32_t remote_btn;
static int32_t remote_enc[NE];

/* ---- the saver ---- A flash write stops the whole chip for a moment: a click or a gap in the sound, and whichever row
 * of lights was on stays on, a flash. So nothing here writes when it is asked to. It is marked, and written when no key
 * is held, no note or echo sounds (fm_quiet) and the panel has been still, with the lights put out first. What was
 * saved is already in memory and plays at once; only its copy in the flash waits. */
#define SAVE_STILL 700u                  /* ms with nothing touched */
#define SAVE_DARK 12u                    /* ms with the lights out before the write: a whole scan of the panel */
static struct { uint8_t want, held, tell; uint32_t dark_at, touched, retry, done; } sv;   /* want: a bit for each object */

static void cue(uint32_t kind)            /* from the main loop */
{
    if (set.cues >= (kind >= CUE_MID ? CUES_ALL : CUES_MOMENTS))
        cues.ask = cues.last = (uint8_t)kind, cues.asked++;
}
static void save_ask(uint32_t obj) { sv.want |= (uint8_t)(1u << obj); }
static void save_touch(void) { sv.touched = plat_ms(); sv.dark_at = 0; }
static int save_may(uint32_t now)
{
    return sv.want && !sv.held && !gen.run && !plat_keys() && !plat_buttons() && !remote_btn && fm_quiet(&eng) && cue_quiet()
           && (int32_t)(now - sv.touched) >= (int32_t)SAVE_STILL     /* (signed: it may be touched in this frame, after now was read) */
           && (!sv.retry || (int32_t)(now - sv.retry) >= 0);
}
static void save_tick(uint32_t now)
{
    static const uint8_t ORDER[3] = {OBJ_USER, OBJ_USER2, OBJ_SETTINGS};
    uint32_t i, obj = OBJ_NOBJ;
    int rc;
    if (!save_may(now)) {
        sv.dark_at = 0;
        return;
    }
    if (!sv.dark_at) {
        sv.dark_at = now | 1u;
        plat_lights(0, 0, 0, 0, 0);
        return;
    }
    if ((int32_t)(now - sv.dark_at) < (int32_t)SAVE_DARK)
        return;
    for (i = 0; i < 3u && obj == OBJ_NOBJ; i++)      /* one object, then look again: a key may be down by now */
        if (sv.want >> ORDER[i] & 1u)
            obj = ORDER[i];
    rc = obj == OBJ_SETTINGS ? plat_store_save(obj, &set, sizeof set)
         : plat_store_save(obj, &user[obj == OBJ_USER2 ? 32u : 0u], 32u * sizeof user[0]);
    if (rc) {
        sv.retry = (now + 5000u) | 1u;
        app_say("NOT SAVED YET", "TRYING AGAIN SOON");
        return;
    }
    sv.retry = 0;
    sv.want &= (uint8_t)~(1u << obj);
    sv.done++;
    if (obj != OBJ_SETTINGS && sv.tell) {
        sv.tell = 0;
        app_say("SAVED", "SAFE TO SWITCH OFF");
        cue(CUE_SAVED);
    }
}

static void settings_apply(void)
{
    midi_ch_in = set.midi_ch;
    eng.tune = (float)set.tune * 0.01f;
    eng.comfort = set.comfort;
    memcpy(gen_p, set.gen, sizeof gen_p);
}

void app_init(void)
{
    fm_init(&eng, &mem, SR);
    storage_load();
    settings_apply();
    slot_patch(set.slot, &stored);
    cur = stored;
    fm_post_patch(&eng, &cur);
    two_cores = plat_cpu2_set(1) == 0;   /* only here: before the audio and the timers start */
}

/* --------------------------------------------------------------------- UI --- */
enum { PG_HOME, PG_EDIT, PG_ENV, PG_LFO, PG_DLY, PG_REV, PG_VOICE, PG_GLO, PG_ARP, PG_CHORDS, PG_EUCLID, PG_TURING, NPAGES };
enum { V_NONE, V_WIRING, V_HARM, V_WAVE, V_ENV, V_LFO, V_ECHO, V_ROOM, V_GLIDE, V_GEN };
/* the generator's settings on the knobs: numbers after the patch's parameters, which they are not */
#define GEN_ID 100
#define IS_GEN(id) ((id) >= GEN_ID)
#define NONE (-1)
#define JUMP_MS 2200u                    /* how long a turned knob's picture stays */
static struct {
    uint8_t page, op, redraw, sel_down, sel_used, saving, slot_to, name_pos, compare, glo, view, z_list, glo_from;     /* z_list: Zoom shows the page's knobs, not the one turned last */
    int16_t touched, end_of;             /* the parameter turned last, or NONE; the one turned against its end */
    uint32_t touched_at, view_until, keys, btn, msg_until, last_note_at, glo_at;
    int8_t held[NKEYS];
    int16_t note;                        /* the note played last, for the pictures */
    uint8_t vel;
    char name[PATCH_NAME_LEN], msg[2][32];
    patch_t keep;                        /* the edit, while A plays */
} ui;

/* the Learning Hub: its menu, or a round of the Ear Trainer. The sound from before waits in keep */
enum { HUB_OFF, HUB_MENU, HUB_TRAIN, HUB_LESSON };
#define HUB_ITEMS (FM_CHAPTERS + FM_EAR_TIERS)
static struct {
    uint8_t mode, tier, tries, reveal, pass, score, ph_part, ph_one;
    uint8_t item, ch, step, done;        /* the menu's row; the lesson, its step, and that step done */
    uint8_t played;                      /* a note was played since the step began, on any keyboard */
    uint32_t hit_at;                     /* on the target since */
    uint32_t clear_at;                   /* SEL + SAVE pressed once in the menu */
    uint32_t ph_at, ph_done, rng;        /* the phrase: begun at (0: not playing), its notes on and off */
    fm_round_t r;
    patch_t keep, keep_stored;
    char text[FM_COACH_MAX + 48u];       /* the clue, the hint or the answer; a lesson's words */
} hub;

static uint32_t len_(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }   /* (the FM-1's C library has no strlen) */
static char *put(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *put_n(char *d, int32_t v)
{
    char t[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0)
        *d++ = '-';
    do t[n++] = (char)('0' + u % 10u); while (u /= 10u);
    while (n)
        *d++ = t[--n];
    *d = 0;
    return d;
}
void app_say(const char *a, const char *b)
{
    uint32_t i, k;
    char t[72];
    for (k = 0; k < 2u; k++) {
        const char *s = k ? b : a;
        for (i = 0; i + 1u < sizeof ui.msg[0] && s && s[i]; i++)
            ui.msg[k][i] = s[i];
        ui.msg[k][i] = 0;
    }
    ui.msg_until = plat_ms() + (set.zoom ? 2600u : 1400u);
    ui.redraw = 1;
    if (ann_on()) {
        put(put(put(t, ui.msg[0]), " "), ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}
static void slot_name(uint32_t s, char *t)
{
    const uint32_t n = s < FM_NFACTORY ? s + 1u : s - FM_NFACTORY + 1u;
    t[0] = s < FM_NFACTORY ? 'F' : 'U';
    t[1] = (char)('0' + n / 10u);
    t[2] = (char)('0' + n % 10u);
    t[3] = 0;
}
static int edited(void) { return memcmp((const uint8_t *)&cur, (const uint8_t *)&stored, PATCH_SIZE - 2u) != 0; }
static int32_t op_param(uint32_t k) { return (int32_t)P_OP(ui.op, k); }

/* what KNOB i + 1 is on this page */
static int32_t knob_param(uint32_t i, int sh)
{
    static const int8_t K[NPAGES][4] = {
        [PG_HOME] = {P_BRIGHT, P_FEEDBACK, P_MOD_DECAY, P_GAIN},
        [PG_LFO] = {P_LFO_WAVE, P_LFO_DEST, P_LFO_RATE, P_LFO_DEPTH},
        [PG_DLY] = {P_DLY_TIME, P_DLY_MIX, P_CHORUS, NONE},
        [PG_REV] = {P_REV_SIZE, P_REV_MIX, NONE, NONE},
        [PG_VOICE] = {P_MONO, P_GLIDE, P_GAIN, NONE},
        [PG_GLO] = {NONE, NONE, NONE, NONE},
        [PG_ARP] = {GEN_ID + GA_PAT, GEN_ID + GA_RATE, GEN_ID + GA_OCT, GEN_ID + GA_GATE},
        [PG_CHORDS] = {GEN_ID + GC_PROG, GEN_ID + GC_VOICE, GEN_ID + GC_RHY, GEN_ID + GC_KEY},
        [PG_EUCLID] = {GEN_ID + GE_STEPS, GEN_ID + GE_HITS, GEN_ID + GE_ROT, GEN_ID + GE_RATE},
        [PG_TURING] = {GEN_ID + GT_LEN, GEN_ID + GT_CHANGE, GEN_ID + GT_RANGE, GEN_ID + GT_RATE}};
    if (ui.page >= PG_ARP && sh && i == 3u)
        return GEN_ID + GEN_TEMPO;
    if (ui.page == PG_EDIT)
        return i == 0u ? op_param(sh ? OP_FIXED : cur.op[ui.op].fixed ? OP_HZ : OP_RATIO)
               : i == 1u ? op_param(OP_FINE) : i == 2u ? op_param(OP_LEVEL) : op_param(sh ? OP_VEL : OP_WAVE);
    if (ui.page == PG_ENV)
        return op_param(OP_A + i);
    return K[ui.page][i];
}
/* a knob's name, range, value and words, whether it is the patch's or the generator's */
static const char *ctl_name(int32_t id) { return IS_GEN(id) ? gen_param((uint32_t)(id - GEN_ID))->name : fm_param((uint32_t)id)->name; }
static void ctl_range(int32_t id, int32_t *lo, int32_t *hi)
{
    if (IS_GEN(id))
        *lo = gen_param((uint32_t)(id - GEN_ID))->lo, *hi = gen_param((uint32_t)(id - GEN_ID))->hi;
    else
        *lo = fm_param((uint32_t)id)->min, *hi = fm_param((uint32_t)id)->max;
}
static int32_t ctl_get(int32_t id) { return IS_GEN(id) ? set.gen[id - GEN_ID] : fm_param_get(&cur, (uint32_t)id); }
static void ctl_text(int32_t id, char *t)
{
    if (IS_GEN(id))
        gen_text((uint32_t)(id - GEN_ID), set.gen[id - GEN_ID], t);
    else
        fm_param_text(&cur, (uint32_t)id, t);
}
static void ctl_coach(int32_t id, char out[FM_COACH_MAX + 1u])
{
    if (IS_GEN(id))
        gen_coach(set.gen, (uint32_t)(id - GEN_ID), out);
    else
        fm_coach(&cur, (uint32_t)id, out);
}
/* the picture that shows what a parameter does */
static uint8_t view_for(int32_t id)
{
    if (id < 0)
        return V_NONE;
    if (IS_GEN(id))
        return V_GEN;
    if (id < P_ALGO)
        switch ((uint32_t)id % OP_N) {
        case OP_WAVE: return V_WAVE;
        case OP_A: case OP_D: case OP_S: case OP_R: return V_ENV;
        default: return V_HARM;
        }
    switch (id) {
    case P_ALGO: return V_WIRING;
    case P_LFO_WAVE: case P_LFO_DEST: case P_LFO_RATE: case P_LFO_DEPTH: return V_LFO;
    case P_MONO: case P_GLIDE: return V_GLIDE;
    case P_DLY_TIME: case P_DLY_MIX: return V_ECHO;
    case P_REV_SIZE: case P_REV_MIX: return V_ROOM;
    case P_MOD_DECAY: return V_ENV;
    default: return V_HARM;
    }
}
static uint8_t view_now(uint32_t now)
{
    static const uint8_t HOME_VIEW[NPAGES] = {V_WIRING, V_HARM, V_ENV, V_LFO, V_ECHO, V_ROOM, V_GLIDE, V_NONE, V_GEN, V_GEN, V_GEN, V_GEN};
    return now < ui.view_until ? ui.view : HOME_VIEW[ui.page];
}

/* settings (GLO) */
enum { G_THEME, G_VEL, G_CH, G_TUNE, G_COMFORT, G_LOWMO, G_ZOOM, G_CUES, G_N };
static const char *const G_NAME[G_N] = {"THEME", "KEY VELOCITY", "MIDI CHANNEL", "MASTER TUNE", "EAR COMFORT", "LOW MOTION", "ZOOM", "SOUND CUES"};
static void glo_text(uint32_t g, char *t);

static void compare_off(void);
static void go(uint8_t page);
static void hub_open(void);
static void hub_close(void);
static int hub_turn(uint32_t enc, int32_t e);
static int hub_press(uint32_t b, int sh);
static void ph_stop(void);
static int tr_shown(int32_t id);
static int tr_covered(void);
static void draw_hub(void);
static void draw_cover(void);
static void draw_status(void);
static int hub_open_target(void);
static const char *hub_words(uint32_t now);
static void les_tick(uint32_t now);
static int les_locked(int32_t id);
static const char *hub_about(uint32_t item);
static void z_draw(uint32_t now);
static void z_set(int on);
static void z_line(int32_t x, int32_t y, int32_t w, uint32_t face, const char *s, uint16_t col, int right);

#include "screen.inc"
#include "panel.inc"
#include "trainer.inc"
#include "lessons.inc"
#include "zoom.inc"
#include "remote.inc"

/* ---------------------------------------------------------------- backup --- */
int app_backup_playing(void) { return gen.run || !fm_quiet(&eng); }
void app_backup_flush(void)              /* a backup reads the flash: what waits is written first (it asks only when quiet) */
{
    if (sv.want & 1u << OBJ_USER) (void)plat_store_save(OBJ_USER, user, 32u * sizeof user[0]);
    if (sv.want & 1u << OBJ_USER2) (void)plat_store_save(OBJ_USER2, &user[32], 32u * sizeof user[0]);
    if (sv.want & 1u << OBJ_SETTINGS) (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    sv.want = 0;
}
void app_backup_hold(int on) { sv.held = (uint8_t)(on != 0); }
void app_backup_restored(void)
{
    hub.mode = HUB_OFF;
    hub.ph_at = 0;
    storage_load();
    settings_apply();
    theme_set(set.theme);
    slot_go(set.slot);
    app_say("RESTORED", "YOUR U PATCHES");
}

void app_ui_init(void)
{
    ui.touched = NONE;
    ui.note = 60;
    gen.last = 60;
    theme_set(set.theme);
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}
void app_input_only(void) { input(); }
#ifdef PLAT_HOST
static uint32_t frame_behind;            /* the tests: the frame read its clock this many ms before what follows happened */
#define FRAME_MS() (plat_ms() - frame_behind)
#else
#define FRAME_MS() plat_ms()
#endif
void app_frame(void)
{
    static uint32_t last;
    const uint32_t now = FRAME_MS();
    fmr_tick(now);
    input();
    z_hold(now);
    ph_tick(now);
    phrase_on = hub.ph_at != 0;
    if (gen.run)                         /* the pictures follow its notes */
        ui.note = gen.last;
    les_tick(now);
    save_tick(now);
    if (!sv.dark_at)
        lights();
    speak();
    if (ui.msg_until && now >= ui.msg_until)
        ui.msg_until = 0, ui.redraw = 1;
    if (!sv.dark_at && (ui.redraw || now - last >= (set.lowmo ? 250u : 33u))) {
        ui.redraw = 0;
        last = now;
        draw(now);
    }
}

#ifdef PLAT_HOST
static int coach_fits(void)              /* every phrase the coach has, wrapped as the screen wraps it: how many run over */
{
    uint32_t id, a, lv, o, bad = 0;
    int32_t v;
    char t[FM_COACH_MAX + 1u];
    cv_begin(240, 38, C_BLACK);
    for (id = 0; id < GEN_NP; id++)
        for (v = gen_param(id)->lo; v <= gen_param(id)->hi; v++)
            for (a = 0; a < 16u; a++) {
                uint8_t p[GEN_NP];
                gen_defaults(p);
                p[GE_STEPS] = (uint8_t)(a + 1u), p[GC_KEY] = (uint8_t)(a % 12u), p[id] = (uint8_t)v;
                gen_coach(p, id, t);
                bad += wrap(6, 1, 228, &FONT_T, 12, 3, t, C_WHITE) > 3u;
            }
    for (id = 0; id < P_N; id++)
        for (a = 0; a < FM_ALGOS; a++)
            for (lv = 0; lv < 2u; lv++)
                for (v = fm_param(id)->min; v <= fm_param(id)->max; v++) {
                    patch_t p;
                    fm_patch_init(&p);
                    p.algo = (uint8_t)a;
                    p.lfo_depth = p.delay_mix = p.reverb_mix = lv ? 50 : 0;
                    for (o = 0; o < FM_OPS; o++)
                        p.op[o].level = lv ? 90 : 0, p.op[o].s = 60, p.op[o].fixed = id < P_ALGO && id % OP_N == OP_HZ;
                    fm_param_set(&p, id, v);
                    fm_coach(&p, id, t);
                    bad += wrap(6, 1, 228, &FONT_T, 12, 3, t, C_WHITE) > 3u;
                }
    return (int)bad;
}
static int texts_fit(void)               /* every value of every control in its cell, in every wiring: how many are too wide */
{
    uint32_t id, a;
    int32_t v;
    int bad = 0;
    char t[24];
    for (id = 0; id < GEN_NP; id++)
        for (v = gen_param(id)->lo; v <= gen_param(id)->hi; v++) {
            gen_text(id, v, t);
            if (text_w(&FONT_T, t) > 53 || text_w(&FONT_T, gen_param(id)->name) > 53) {
                printf("  %s \"%s\" is %d wide\n", gen_param(id)->name, t, (int)text_w(&FONT_T, t));
                bad++;
            }
        }
    for (id = 0; id < P_N; id++) {
        bad += text_w(&FONT_T, fm_param(id)->name) > 53;
        for (a = 0; a < FM_ALGOS; a++)
            for (v = fm_param(id)->min; v <= fm_param(id)->max; v++) {
                patch_t p;
                fm_patch_init(&p);
                p.algo = (uint8_t)a;
                fm_param_set(&p, id, v);
                fm_param_text(&p, id, t);
                if (id != P_ALGO && text_w(&FONT_T, t) > 53) {     /* (the algorithm has a line of its own) */
                    printf("  %s \"%s\" is %d wide\n", fm_param(id)->name, t, (int)text_w(&FONT_T, t));
                    bad++;
                }
            }
    }
    return bad;
}
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "gen_run")) return *got = gen.run, 1;
    if (!strcmp(what, "gen_mode")) return *got = set.gen[GEN_MODE], 1;
    if (!strcmp(what, "gen_notes")) return *got = (int)gen.notes, 1;
    if (!strcmp(what, "gen_tempo")) return *got = gen_p[GEN_TEMPO], 1;
    if (!strcmp(what, "gen_held")) return *got = gen.nheld, 1;
    if (!strcmp(what, "gen_key")) return *got = set.gen[GC_KEY], 1;
    if (!strcmp(what, "texts_too_wide")) return *got = texts_fit(), 1;
    if (!strcmp(what, "slot")) *got = set.slot;
    else if (!strcmp(what, "u_slot")) *got = (int)set.slot - (int)FM_NFACTORY + 1;
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "op")) *got = ui.op + 1;
    else if (!strcmp(what, "view")) *got = view_now(plat_ms());
    else if (!strcmp(what, "voices")) *got = (int)fm_active(&eng);
    else if (!strcmp(what, "algo")) *got = eng.algo + 1;
    else if (!strcmp(what, "edited")) *got = edited();
    else if (!strcmp(what, "compare")) *got = ui.compare;
    else if (!strcmp(what, "saving")) *got = ui.saving;
    else if (!strcmp(what, "waiting")) *got = sv.want != 0;
    else if (!strcmp(what, "saves")) *got = (int)sv.done;
    else if (!strcmp(what, "quiet")) *got = fm_quiet(&eng);
    else if (!strcmp(what, "bright")) *got = eng.patch.brightness;
    else if (!strcmp(what, "fixed1")) *got = eng.patch.op[0].fixed;
    else if (!strcmp(what, "level2")) *got = eng.patch.op[1].level;
    else if (!strcmp(what, "ratio2")) *got = eng.patch.op[1].ratio;
    else if (!strcmp(what, "vel")) *got = ui.vel;
    else if (!strcmp(what, "vel_mode")) *got = set.vel_mode;
    else if (!strcmp(what, "octave")) *got = set.octave;
    else if (!strcmp(what, "coach_lines")) *got = (int)coach_lines;
    else if (!strcmp(what, "hub")) *got = hub.mode;
    else if (!strcmp(what, "tier")) *got = hub.tier + 1;
    else if (!strcmp(what, "item")) *got = hub.item;
    else if (!strcmp(what, "chapter")) *got = hub.ch + 1;
    else if (!strcmp(what, "step")) *got = hub.step + 1;
    else if (!strcmp(what, "done")) *got = hub.done;
    else if (!strcmp(what, "learnt1")) *got = set.learnt[0];
    else if (!strcmp(what, "learnt3")) *got = set.learnt[2];
    else if (!strcmp(what, "walk")) *got = les_walk();
    else if (!strcmp(what, "tries")) *got = hub.tries;
    else if (!strcmp(what, "reveal")) *got = hub.reveal;
    else if (!strcmp(what, "pass")) *got = hub.pass;
    else if (!strcmp(what, "match")) *got = (int)fm_ear_score(&cur, &hub.r);
    else if (!strcmp(what, "phrase")) *got = !hub.ph_at ? 0 : 1 + hub.ph_part;
    else if (!strcmp(what, "covered")) *got = tr_covered();
    else if (!strcmp(what, "stars")) *got = set.stars[0] * 10000 + set.stars[1] * 100 + set.stars[2];
    else if (!strcmp(what, "text_lines")) *got = (cv_begin(240, 38, C_BLACK), (int)wrap(6, 1, 228, &FONT_T, 12, 3, hub.text, C_WHITE));
    else if (!strcmp(what, "cheat")) {   /* the tests' way to a right answer */
        cur = hub.r.target;
        fm_post_patch(&eng, &cur);
        *got = 1;
    } else if (!strncmp(what, "seed", 4)) {
        hub.rng = (uint32_t)atoi(what + 4);
        *got = 1;
    }
    else if (!strncmp(what, "behind", 6)) {
        frame_behind = (uint32_t)atoi(what + 6);
        *got = 1;
    }
    else if (!strcmp(what, "cues")) *got = set.cues;
    else if (!strcmp(what, "cue")) *got = cues.ask ? cues.ask : cues.kind;
    else if (!strcmp(what, "cue_last")) *got = cues.last;
    else if (!strcmp(what, "cue_count")) *got = (int)cues.asked;
    else if (!strcmp(what, "learnt_all")) { int c, n = 0; for (c = 0; c < (int)FM_CHAPTERS; c++) n += set.learnt[c]; *got = n; }
    else if (!strcmp(what, "zoom")) *got = set.zoom;
    else if (!strcmp(what, "zoom_small_coach")) *got = z_small(0);
    else if (!strcmp(what, "zoom_small_words")) *got = z_small(1);
    else if (!strcmp(what, "z_list")) *got = ui.z_list;
    else if (!strcmp(what, "coach_too_long")) *got = coach_fits();
    else if (!strcmp(what, "two_cores")) *got = two_cores;
    else return 0;
    return 1;
}
#endif
