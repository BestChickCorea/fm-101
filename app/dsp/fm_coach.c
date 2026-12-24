/* SPDX-License-Identifier: MPL-2.0 */
#include "fm_coach.h"
#include "fastmath.h"

typedef struct { char *at, *end; } w_t;
static void s_(w_t *w, const char *s) { while (*s && w->at < w->end) *w->at++ = *s++; *w->at = 0; }
static void u_(w_t *w, uint32_t v)
{
    char t[11];
    uint32_t n = 10u;
    t[10] = 0;
    do t[--n] = (char)('0' + v % 10u); while (v /= 10u);
    s_(w, t + n);
}
/* (a divide is a 64-bit multiply on this chip, and one beside memory loads can leave a register a bit off: felucca-bsp
 * docs/CPU.md. In a function of its own it can't) */
static uint32_t __attribute__((noinline)) tenth(uint32_t v) { return v / 10u; }
static void one(w_t *w, float x)         /* one decimal */
{
    const uint32_t v = (uint32_t)(x * 10.0f + 0.5f), u = tenth(v);
    u_(w, u), s_(w, "."), u_(w, v - u * 10u);
}
static void op_(w_t *w, uint32_t o) { s_(w, "OP "), u_(w, o + 1u); }
static int is_int(float x) { return fm_fabsf(x - fm_floorf(x + 0.5f)) < 0.012f; }

int32_t fm_drives(uint32_t algo, uint32_t op)
{
    static const int8_t D[FM_ALGOS][FM_OPS] = {{-1, -1, -1}, {-1, 0, -1}, {-1, 0, 0}, {-1, -1, 0}, {-1, 0, 1}};
    return D[algo < FM_ALGOS ? algo : 0u][op < FM_OPS ? op : 0u];
}
static void target(w_t *w, const patch_t *p, uint32_t o)     /* "OP 1", or "OP 1 and 2" for the split */
{
    if (p->algo == 3u)
        s_(w, "OP 1 and 2");
    else
        op_(w, (uint32_t)fm_drives(p->algo, o));
}

static void ratio(w_t *w, const patch_t *p, uint32_t o)
{
    const float r = fm_ratio_at(p->op[o].ratio);
    const int32_t d = fm_drives(p->algo, o);
    if (p->op[o].fixed) {
        op_(w, o), s_(w, " is FIXED, so its ratio waits. SEL + this knob: back to RATIO.");
        return;
    }
    if (d < 0) {                                             /* heard: a note of its own */
        if (r == 1.0f) s_(w, "The key's own pitch. This is the note people will name.");
        else if (r == 0.5f) s_(w, "An octave below the key: weight underneath.");
        else if (r == 2.0f) s_(w, "An octave above the key: brighter, still the same note.");
        else if (r == 3.0f) s_(w, "Harmonic 3: an octave and a fifth up. Organ drawbars use this one.");
        else if (r == 4.0f || r == 8.0f || r == 16.0f) s_(w, "Whole octaves above the key: sparkle that never clashes.");
        else if (is_int(r)) s_(w, "Harmonic "), u_(w, (uint32_t)(r + 0.5f)), s_(w, " of the key: it blends in as brightness, not as a new note.");
        else if (is_int(r * 2.0f)) s_(w, "Half way between two harmonics: it stands apart, like a chime over the note.");
        else s_(w, "Not a whole number: you hear a second pitch that isn't in the key's harmonics.");
        return;
    }
    if (!p->op[o].level) {
        op_(w, o), s_(w, "'s index is 0, so this changes nothing yet. Turn up its LEVEL to hear it.");
        return;
    }
    if (p->op[d].fixed) {
        s_(w, "It swings a fixed pitch: a different clang on every key.");
        return;
    }
    {
        const float q = r / fm_ratio_at(p->op[d].ratio);
        if (fm_fabsf(q - 1.0f) < 0.012f) s_(w, "The same pitch as "), target(w, p, o), s_(w, ": every harmonic appears. Full, like brass or a saw.");
        else if (fm_fabsf(q - 2.0f) < 0.012f) s_(w, "Twice "), target(w, p, o), s_(w, ": only odd harmonics. Hollow, like a clarinet or a square.");
        else if (fm_fabsf(q - 3.0f) < 0.012f) s_(w, "Three times "), target(w, p, o), s_(w, ": every third harmonic is missing. Thin and nasal.");
        else if (fm_fabsf(q - 0.5f) < 0.012f) s_(w, "Half of "), target(w, p, o), s_(w, ": harmonics between the old ones. The note seems to drop an octave.");
        else if (is_int(q) && q > 8.5f) u_(w, (uint32_t)(q + 0.5f)), s_(w, " times "), target(w, p, o), s_(w, ": a few harmonics, very high. The tine of an electric piano.");
        else if (is_int(q)) u_(w, (uint32_t)(q + 0.5f)), s_(w, " times "), target(w, p, o), s_(w, ": wide gaps between harmonics. In tune, clear and glassy.");
        else if (is_int(q * 2.0f)) s_(w, "Ends in a half: the new harmonics fall between the key's. In tune, but bell-like.");
        else s_(w, "Not a whole multiple: the harmonics don't line up with the key. This is how bells are made.");
    }
}

static void fine(w_t *w, const patch_t *p, uint32_t o)
{
    const int32_t v = p->op[o].fine;
    const float hz = 261.63f * fm_ratio_at(p->op[o].ratio) * fm_fabsf(fm_exp2f((float)v * (1.0f / 1200.0f)) - 1.0f);
    if (!v) s_(w, "Exactly in tune: nothing beats. Steady, and a little cold.");
    else if (p->op[o].fixed) s_(w, v < 0 ? "The fixed pitch, a hair lower." : "The fixed pitch, a hair higher.");
    else if (hz < 0.95f) s_(w, "It drifts against the others about once every "), one(w, 1.0f / hz), s_(w, " s at middle C: slow life.");
    else if (hz < 7.0f) s_(w, "About "), one(w, hz), s_(w, hz < 3.0f ? " beats a second at middle C: a chorus." : " beats a second at middle C: a fast shimmer.");
    else s_(w, "Too far apart to beat: it starts to sound out of tune.");
}

/* near index 2.4 a carrier's own pitch cancels (J0 is 0), unless a harmonic folded back past zero lands on it: that
 * happens when 2 / ratio is whole (x1, x2, x0.5), and with a second modulator or a stack there is no telling */
static int vanishes(const patch_t *p, uint32_t o, int32_t d)
{
    const float q = fm_ratio_at(p->op[o].ratio) / fm_ratio_at(p->op[d].ratio);
    return p->algo == 1u && !p->op[o].fixed && !p->op[d].fixed && p->op[d].wave == WAVE_SINE && p->op[o].wave == WAVE_SINE
           && p->brightness == 64u && !is_int(2.0f / q);
}
static void level(w_t *w, const patch_t *p, uint32_t o)
{
    const uint32_t v = p->op[o].level;
    const int32_t d = fm_drives(p->algo, o);
    const float i = fm_index_at((float)v);
    if (d < 0) {
        if (!v) op_(w, o), s_(w, " is silent.");
        else op_(w, o), s_(w, v < 64u ? " is a carrier: you hear it, quietly, behind the others." : " is a carrier: you hear it directly. This is plain volume.");
        return;
    }
    if (!v) { s_(w, "Index 0: "), op_(w, o), s_(w, " does nothing. "), target(w, p, o), s_(w, " keeps its own plain shape."); return; }
    if (i >= 2.1f && i < 2.7f && vanishes(p, o, d)) s_(w, "Near 2.4 "), target(w, p, o), s_(w, "'s own pitch almost vanishes. All its energy is in the new harmonics.");
    else if (i < 0.3f) s_(w, "A trace: one faint pair of new harmonics around "), target(w, p, o), s_(w, ".");
    else if (i < 2.7f) s_(w, "About "), u_(w, (uint32_t)(i + 1.5f)), s_(w, " pairs of new harmonics around "), target(w, p, o), s_(w, ". More index, more pairs.");
    else if (i < 5.0f) s_(w, "About "), u_(w, (uint32_t)(i + 1.5f)), s_(w, " pairs of harmonics now. Bright and edgy, and the bottom is thinning.");
    else s_(w, "Over "), u_(w, (uint32_t)(i + 1.0f)), s_(w, " pairs of harmonics: buzzing, metallic. High keys get less, so nothing folds back.");
}

static void env(w_t *w, const patch_t *p, uint32_t o, uint32_t k)
{
    const fm_op_t *q = &p->op[o];
    const int heard = fm_drives(p->algo, o) < 0;
    if (!q->level) { op_(w, o), s_(w, "'s level is 0, so you won't hear this envelope yet. Raise its LEVEL first."); return; }
    if (k == OP_A) {
        const float ms = fm_env_ms((float)q->a);
        if (ms < 8.0f) s_(w, heard ? "Instant: the note starts with a hit." : "Instant: the brightest moment is the very start, like a strike.");
        else if (ms < 80.0f) s_(w, heard ? "A soft edge: breath rather than a hit." : "The brightness blooms just after the note starts. Brass does this.");
        else s_(w, heard ? "The note swells in slowly: a pad." : "The sound starts pure and slowly fills with harmonics.");
    } else if (k == OP_D) {
        const float ms = fm_env_ms((float)q->d);
        if (q->s > 120u) s_(w, "SUSTAIN is full, so there is nothing to fall to. Lower it to hear the decay.");
        else if (ms < 120.0f) s_(w, heard ? "Gone almost at once: a tap or a drum." : "A flash of brightness, then plain: a click or a mallet.");
        else if (ms < 1500.0f) s_(w, heard ? "It dies away like a plucked string." : "Bright, then mellow, as a real string or tine fades.");
        else s_(w, heard ? "A long fade: a bell or a piano left to ring." : "The brightness drains away slowly while the note rings.");
    } else if (k == OP_S) {
        if (!q->s) s_(w, heard ? "Holding the key doesn't hold the sound: struck, not blown." : "The brightness fades out completely, even while you hold.");
        else if (q->s < 100u) s_(w, heard ? "The note settles to a quieter level while you hold." : "The tone settles to this much brightness while you hold.");
        else s_(w, heard ? "It holds at full level, like an organ." : "It stays bright for as long as you hold.");
    } else {
        const float ms = fm_env_ms((float)q->r);
        if (!heard) s_(w, ms < 60.0f ? "Let go and the brightness is cut first: the end is dull." : "The brightness lingers in the tail after you let go.");
        else if (ms < 60.0f) s_(w, "Let go and it stops dead: tight and rhythmic.");
        else if (ms < 700.0f) s_(w, "Let go and it fades naturally.");
        else s_(w, "It rings on long after you let go. Chords will overlap.");
    }
}

void fm_coach(const patch_t *p, uint32_t id, char out[FM_COACH_MAX + 1u])
{
    w_t b, *w = &b;
    const uint32_t o = id / OP_N;
    b.at = out;
    b.end = out + FM_COACH_MAX;
    *out = 0;
    if (id < P_ALGO) {
        const fm_op_t *q = &p->op[o];
        const int heard = fm_drives(p->algo, o) < 0;
        switch (id % OP_N) {
        case OP_RATIO: ratio(w, p, o); break;
        case OP_FIXED: s_(w, q->fixed ? "Every key plays this one frequency. For thumps, clicks and drums." : "It follows the keys again, by its ratio."); break;
        case OP_HZ:
            if (!q->fixed) s_(w, "Waiting: it plays only when PITCH is FIXED.");
            else if (fm_fixed_hz((float)q->fixed_hz) < 90.0f) s_(w, heard ? "Low and fixed: the body of a kick drum." : "Slow swings: a growl under the note.");
            else s_(w, heard ? "The same pitch on every key: a drum or a block." : "The same buzz on every key, so each key's tone differs.");
            break;
        case OP_FINE: fine(w, p, o); break;
        case OP_LEVEL: level(w, p, o); break;
        case OP_VEL:
            if (!q->vel) s_(w, "Every key press sounds the same here, soft or hard.");
            else if (heard) s_(w, q->vel < 70u ? "Harder keys are a little louder." : "Soft keys whisper, hard keys shout.");
            else s_(w, q->vel < 70u ? "Harder keys are a little brighter. Tap lightly, then press firmly." : "Hitting harder now changes the tone, not just the volume. That is FM's great trick.");
            break;
        case OP_WAVE:
            if (q->wave == WAVE_SINE) s_(w, "One pure harmonic: whatever else you hear comes from FM.");
            else if (q->wave == WAVE_HALF) s_(w, "Half a sine: a little warmth on even harmonics, before any FM.");
            else if (q->wave == WAVE_ABS) s_(w, "A folded sine: it repeats twice as fast, so it sounds an octave up.");
            else s_(w, "Odd harmonics only: hollow and reedy before any FM.");
            break;
        default: env(w, p, o, id % OP_N); break;
        }
        return;
    }
    switch (id) {
    case P_ALGO: {
        static const char *const T[FM_ALGOS] = {
            "Three carriers side by side. No FM at all: you are adding sines, like an organ.",
            "OP 2 bends OP 1, and OP 3 plays along clean. A struck tone with body beneath it.",
            "OP 2 and OP 3 both bend OP 1. Two sets of harmonics meet in one voice.",
            "OP 3 bends both carriers at once: two related tones that move together.",
            "OP 3 bends OP 2, which bends OP 1. Harmonics of harmonics: the wildest of the five."};
        s_(w, T[p->algo < FM_ALGOS ? p->algo : 0u]);
        break;
    }
    case P_FEEDBACK:
        if (!p->op[2].level) s_(w, "OP 3's level is 0, so its feedback can't be heard. Raise it first.");
        else if (!p->feedback) s_(w, "OP 3 is left alone: a clean sine.");
        else if (p->feedback < 60u) s_(w, "OP 3 hears a little of itself and leans over: a sine turning into a saw.");
        else if (p->feedback <= 106u) s_(w, "OP 3 has folded into a saw: every harmonic, from one operator.");
        else s_(w, "Past the saw it never repeats itself: pitch dissolves into noise. Good for drums.");
        break;
    case P_LFO_WAVE: {
        static const char *const T[LFO_NWAVES] = {"Smooth, round movement.", "Straight up, straight down: a steady sweep.",
                                                  "Two places, back and forth: a trill or a chop.", "A new random place every cycle: a restless robot."};
        s_(w, T[p->lfo_wave < LFO_NWAVES ? p->lfo_wave : 0u]);
        if (!p->lfo_depth) s_(w, " Raise DEPTH to hear it.");
        break;
    }
    case P_LFO_DEST:
        if (p->lfo_dest == DEST_INDEX && p->algo == 0u) s_(w, "There are no modulators in this wiring, so the index has nothing to move.");
        else s_(w, p->lfo_dest == DEST_PITCH ? "The pitch moves: vibrato, like a singer's." : p->lfo_dest == DEST_INDEX ? "The index moves: harmonics come and go. FM's answer to a filter sweep." : "The volume moves: tremolo.");
        if (!p->lfo_depth && p->algo) s_(w, " Raise DEPTH.");
        break;
    case P_LFO_RATE: {
        const float hz = fm_lfo_hz((float)p->lfo_rate);
        if (!p->lfo_depth) s_(w, "DEPTH is 0, so nothing moves yet.");
        else if (hz < 0.95f) s_(w, "One sweep every "), one(w, 1.0f / hz), s_(w, " s: slow enough to follow.");
        else s_(w, hz < 4.0f ? "A gentle pulse." : hz < 8.0f ? "The speed of a natural vibrato." : "So fast it becomes a texture.");
        break;
    }
    case P_LFO_DEPTH: s_(w, !p->lfo_depth ? "No movement." : p->lfo_depth < 40u ? "Subtle: you feel it more than hear it." : p->lfo_depth < 90u ? "Clearly moving." : "Extreme: the movement is the sound."); break;
    case P_MONO: s_(w, p->mono ? "One note at a time. Overlap two keys and it slides without a new attack." : "Up to eight notes at once."); break;
    case P_GLIDE: s_(w, !p->glide ? "Each note starts on its own pitch." : fm_glide_ms((float)p->glide) < 60.0f ? "A quick scoop into each note." : "The pitch slides up or down to each new note."); break;
    case P_DLY_TIME:
        if (!p->delay_mix) s_(w, "DELAY is off, so this waits.");
        else s_(w, fm_delay_ms((float)p->delay_time) < 90.0f ? "So short it thickens the note instead of repeating it." : "Echoes, left then right.");
        break;
    case P_DLY_MIX: s_(w, !p->delay_mix ? "No echoes." : p->delay_mix < 64u ? "A few quiet repeats behind the note." : "Many loud repeats. They will pile up under fast playing."); break;
    case P_REV_SIZE: s_(w, !p->reverb_mix ? "REVERB is off, so this waits." : p->reverb_size < 50u ? "A small room: close walls." : p->reverb_size < 95u ? "A hall: a second or two of tail." : "A huge space. The tail outlasts the note."); break;
    case P_REV_MIX: s_(w, !p->reverb_mix ? "Dry: the bare FM sound." : p->reverb_mix < 60u ? "Some air around the sound." : "The sound moves far away."); break;
    case P_CHORUS: s_(w, !p->chorus ? "Off: one source, dead centre." : p->chorus == 1u ? "A slow second copy: wide and soft." : "A deeper, faster copy: lush, a little seasick."); break;
    case P_BRIGHT:
        if (p->algo == 0u) s_(w, "Nothing modulates in this wiring, so there is no index to scale. Try ALGORITHM 2.");
        else if (p->brightness == 64u) s_(w, "Every index exactly as the patch sets it.");
        else s_(w, !p->brightness ? "Every index at zero: only bare carriers are left." : p->brightness < 64u ? "Every index pulled down together: rounder and darker." : "Every index pushed up together: brighter, then harsher.");
        break;
    case P_MOD_DECAY:
        if (p->algo == 0u) s_(w, "Nothing modulates in this wiring, so there is no brightness to fade.");
        else if (p->mod_decay == 64u) s_(w, "Brightness fades at the speed the patch sets.");
        else s_(w, p->mod_decay < 64u ? "Brightness fades sooner: closer to a pluck." : "Brightness hangs on longer: closer to a blown or bowed sound.");
        break;
    default: s_(w, p->gain == 100u ? "The level this patch was made at." : p->gain < 100u ? "Quieter overall. The tone doesn't change." : "Louder overall. Very loud chords are held under the limit."); break;
    }
}
