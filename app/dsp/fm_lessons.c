/* SPDX-License-Identifier: MPL-2.0 */
#include "fm_lessons.h"

/* ratios by their place in the table */
enum { X05 = 0, X1 = 3, X141 = 6, X2 = 10, X276 = 13, X3 = 15, X35 = 17, X4 = 19, X5 = 22, X7 = 27, X14 = 43 };
#define P(o, k) P_OP((o) - 1, OP_##k)
#define END {255, 0}
#define LOOK(pg, op, text, ...) {LS_LOOK, 0, pg, (op) - 1, text, "", END, {__VA_ARGS__}}
#define GO(act, pg, op, text, done, ...) {LS_DO, act, pg, (op) - 1, text, done, END, {__VA_ARGS__}}
#define AIM(pg, op, id, v, text, done, ...) {LS_TARGET, 0, pg, (op) - 1, text, done, {id, v}, {__VA_ARGS__}}
#define FIX(text, done, f, ...) {LS_FIX, f, LP_HOME, 0, text, done, END, {__VA_ARGS__}}

static const fm_step_t AROUND[] = {
    GO(DO_KEY, LP_HOME, 1, "Play a key. This electric piano is made of three sine waves and nothing else.",
       "Play as you turn things: the keys are how you hear a change.", END),
    AIM(LP_HOME, 1, P_BRIGHT, 100, "Turn KNOB 1 to the yellow mark. Keep playing while you turn.",
        "Brighter. As you turned, this line told you what was happening. It always will.", END),
    GO(DO_EDIT, LP_HOME, 1, "The boxes are operators: one sine wave each. Press EDIT to open one.",
       "Its pitch, tuning, level and shape. Press EDIT again for the next operator.", END),
    GO(DO_OP3, LP_EDIT, 1, "Turn PRESETS until you are on OPERATOR 3. It works from every page.",
       "ALGORITHM works everywhere too: it rewires the three.", END),
    GO(DO_COMPARE, LP_HOME, 1, "Turn any knob a little. Then hold SEL and press FX to hear before and after.",
       "A is before, B is yours. Use it whenever you wonder if a change helped.", END)};
static const fm_step_t ADDING[] = {
    LOOK(LP_EDIT, 1, "One sine wave: a single harmonic, the plainest sound there is. Play low and high.",
         {P_ALGO, 0}, {P(1, LEVEL), 110}, {P(2, RATIO), X2}, {P(3, RATIO), X4}, END),
    AIM(LP_EDIT, 2, P(2, LEVEL), 96, "OPERATOR 2 plays an octave higher, but it is silent. Turn up its LEVEL, KNOB 3.",
        "Two sines, yet you hear one brighter note. Your ear joins them.", END),
    AIM(LP_EDIT, 2, P(2, RATIO), X3, "Now its RATIO, KNOB 1: from x2 up to x3.",
        "Three times the pitch: an octave and a fifth. Whole numbers blend in.", END),
    AIM(LP_EDIT, 3, P(3, LEVEL), 84, "Add OPERATOR 3 at x4 the same way: LEVEL up.",
        "Three drawbars of an organ. This is adding: three sines, three harmonics.", END),
    AIM(LP_EDIT, 3, P(3, FINE), 8, "OPERATOR 3 now plays the key's own pitch. Move FINE, KNOB 2, to +8 and hold a note.",
        "It swells and fades: two pitches a hair apart drift in and out of step. That is beating. F40 DRIFT.",
        {P(3, RATIO), X1}, {P(3, LEVEL), 110}, {P(2, LEVEL), 0}, END)};
static const fm_step_t INDEX_[] = {
    AIM(LP_HOME, 2, P_ALGO, 1, "Two equal sines, added. Turn ALGORITHM to 2, so OP 2 bends OP 1 instead.",
        "Same two sines, but new harmonics appeared. That is FM: one wave bending another.",
        {P_ALGO, 0}, {P(1, LEVEL), 115}, {P(2, RATIO), X1}, {P(2, LEVEL), 58}, END),
    AIM(LP_EDIT, 2, P(2, LEVEL), 78, "OP 2 is a modulator now. Its LEVEL is called the index. Turn it up to the mark.",
        "More index, more harmonics. It works like opening a filter, but from nothing.", END),
    AIM(LP_EDIT, 2, P(2, LEVEL), 112, "Further. Watch the harmonics spread to the right as you go.",
        "Buzzing now. The low harmonics thinned out: their energy moved upwards.", END),
    AIM(LP_EDIT, 2, P(2, LEVEL), 22, "And all the way back down, almost to nothing.",
        "Nearly a pure sine again. Index is FM's brightness control. F25 GROWL BASS moves it by itself.", END)};
static const fm_step_t TUNED[] = {
    AIM(LP_EDIT, 2, P(2, RATIO), X1, "RATIO decides which harmonics appear. Turn it down from x5 to x1.",
        "x1 makes every harmonic: full, like brass or a saw wave.",
        {P_ALGO, 1}, {P(1, LEVEL), 112}, {P(2, RATIO), X5}, {P(2, LEVEL), 74}, END),
    AIM(LP_EDIT, 2, P(2, RATIO), X2, "Now x2. Listen to the middle of the sound go missing.",
        "Only odd harmonics: hollow, like a clarinet or a square wave.", END),
    AIM(LP_EDIT, 2, P(2, RATIO), X3, "And x3.", "Every third harmonic is missing: thinner and more nasal.", END),
    AIM(LP_EDIT, 2, P(2, RATIO), X14, "With less index, go right up to x14.",
        "A few harmonics, very high up: the tine of an electric piano.", {P(2, LEVEL), 44}, END),
    AIM(LP_EDIT, 2, P(2, RATIO), X05, "Last, all the way down to x0.50.",
        "New harmonics between the old ones: it seems to drop an octave. For high whole ratios: F32 MUSIC BOX.", {P(2, LEVEL), 74}, END)};
static const fm_step_t BELLS[] = {
    AIM(LP_EDIT, 2, P(2, RATIO), X35, "This rings, but it isn't a bell. Turn OP 2's RATIO to x3.50.",
        "Its harmonics fall between the key's. In tune, but already bell-like.",
        {P_ALGO, 1}, {P(1, LEVEL), 118}, {P(1, D), 104}, {P(1, S), 0}, {P(1, R), 100}, {P(2, RATIO), X2}, {P(2, LEVEL), 72},
        {P(2, D), 98}, {P(2, S), 0}, {P(2, R), 98}),
    AIM(LP_EDIT, 2, P(2, RATIO), X276, "Now x2.76, a ratio measured from real metal bars.",
        "Nothing lines up with the key any more. That clash is what metal sounds like.", END),
    AIM(LP_EDIT, 2, P(2, RATIO), X141, "And x1.41.", "Darker and stranger: a gong or a temple bell.", END),
    AIM(LP_ENV, 1, P(1, D), 60, "Shorten it. This is OP 1's envelope: turn DECAY, KNOB 2, down.",
        "The same metal, now a block: how long it rings is its size. F30 GAMELAN clashes and rings on.", END)};
static const fm_step_t LOUD[] = {
    AIM(LP_ENV, 1, P(1, S), 0, "Hold a key: it holds, like an organ. Turn OP 1's SUSTAIN, KNOB 3, to zero.",
        "Now it dies away while you hold: struck, not blown.",
        {P_ALGO, 1}, {P(1, LEVEL), 116}, {P(1, D), 62}, {P(1, R), 30}, {P(2, RATIO), X1}, {P(2, LEVEL), 62}, END),
    AIM(LP_ENV, 1, P(1, D), 96, "Turn DECAY up. Hold a key and follow the dot.",
        "A longer fall: from a pluck towards a piano.", END),
    AIM(LP_ENV, 1, P(1, A), 54, "Sustain is back up. Now ATTACK, KNOB 1: make it swell in.",
        "No strike at all: strings or a pad. The start says most about what an instrument is.", {P(1, S), 110}, END),
    AIM(LP_ENV, 1, P(1, R), 88, "Turn RELEASE up, KNOB 4. Listen after you let go.",
        "It rings on after your hand has left. All four at work: F37 STRINGS swells, F46 HARP rings.", END)};
static const fm_step_t BRIGHT[] = {
    AIM(LP_ENV, 2, P(2, S), 0, "OP 2 has an envelope too, and it moves the brightness. Turn its SUSTAIN to zero.",
        "It starts bright and mellows as it rings. Real strings do exactly this.",
        {P_ALGO, 1}, {P(1, LEVEL), 116}, {P(1, D), 100}, {P(1, S), 60}, {P(1, R), 44}, {P(2, RATIO), X1}, {P(2, LEVEL), 90}, {P(2, D), 80}, END),
    AIM(LP_ENV, 2, P(2, D), 36, "Now make the brightness fade fast: OP 2's DECAY down.",
        "Just a flash of brightness: a pick on a string.", END),
    AIM(LP_ENV, 2, P(2, A), 50, "Its sustain is up again. Turn OP 2's ATTACK up, so the brightness comes late.",
        "It blooms after the note starts. This is the secret of FM brass.", {P(2, S), 100}, {P(1, S), 120}, {P(1, A), 18}, END),
    AIM(LP_HOME, 1, P_MOD_DECAY, 104, "On Home, MOD DECAY, KNOB 3, stretches every modulator's fade at once. Turn it up.",
        "One knob from pluck to bow. F26 SLAP BASS is this lesson at full speed.", {P(2, A), 0}, {P(2, S), 0}, {P(2, D), 46}, END)};
static const fm_step_t TOUCH[] = {
    AIM(LP_EDIT, 2, P(2, VEL), 112, "Hold SEL and turn KNOB 4: OP 2's VELOCITY. Then tap a key lightly, and press one firmly.",
        "Firmer is brighter, not just louder. A MIDI keyboard gives you finer control still.",
        {P_ALGO, 1}, {P(1, LEVEL), 118}, {P(1, D), 92}, {P(1, S), 0}, {P(1, R), 44}, {P(2, RATIO), X1}, {P(2, LEVEL), 92}, {P(2, D), 70}, {P(2, S), 20}),
    AIM(LP_EDIT, 1, P(1, VEL), 64, "The same for OP 1, the one you hear.",
        "Now loudness follows too. Together they feel like an instrument.", END),
    AIM(LP_VOICE, 1, P_MONO, 1, "Turn KNOB 1 to MONO. Hold one key and tap another.",
        "One note at a time, the last one. Most leads and basses are played this way.", {P(1, S), 110}, END),
    AIM(LP_VOICE, 1, P_GLIDE, 84, "Turn up GLIDE, KNOB 2, and play overlapping keys.",
        "The pitch slides from key to key, like a voice. F34 TOUCH LEAD answers to both: touch and glide.", END)};
static const fm_step_t FEEDBACK[] = {
    AIM(LP_HOME, 3, P_FEEDBACK, 62, "Only OP 3 sounds, a sine. FEEDBACK, KNOB 2, lets it bend itself. Turn it up.",
        "The sine leans over. It is making its own harmonics.",
        {P_ALGO, 0}, {P(1, LEVEL), 0}, {P(3, LEVEL), 116}, {P(3, RATIO), X1}, END),
    AIM(LP_HOME, 3, P_FEEDBACK, 101, "On, to 80%.", "A saw wave, from a single operator.", END),
    AIM(LP_HOME, 3, P_FEEDBACK, 127, "And all the way.", "It never repeats itself now: noise. Wind, breath and snares start here.", END),
    AIM(LP_EDIT, 1, P(1, WAVE), WAVE_HALF, "Another way to start richer: OP 1's WAVE, KNOB 4. Try HALF.",
        "Half a sine, the rest cut flat: some harmonics before any FM.", {P(3, LEVEL), 0}, {P_FEEDBACK, 0}, {P(1, LEVEL), 116}, END),
    AIM(LP_EDIT, 1, P(1, WAVE), WAVE_ODD, "Turn on past ABS, an octave up, to ODD.",
        "Hollow and reedy. F27 GRIT BASS is this lesson: feedback, and ODD beneath it.", END)};
static const fm_step_t YSUM[] = {
    AIM(LP_EDIT, 3, P(3, LEVEL), 56, "OP 2 and OP 3 both point at OP 1 now. Turn up OP 3's LEVEL.",
        "A second set of harmonics on top of the first: body from one, edge from the other.",
        {P_ALGO, 2}, {P(1, LEVEL), 114}, {P(1, D), 100}, {P(1, S), 40}, {P(1, R), 60}, {P(2, RATIO), X1}, {P(2, LEVEL), 62}, {P(3, RATIO), X7}, END),
    AIM(LP_EDIT, 3, P(3, RATIO), X141, "Turn OP 3's RATIO down to x1.41.",
        "Two sets that don't agree: a gong. OP 2 alone would still be in tune.", END),
    AIM(LP_ENV, 3, P(3, D), 34, "OP 3's sustain is now zero. Turn its DECAY down.",
        "The clash is only the first instant, then the clean tone rings. F31 KALIMBA is made this way.", {P(3, S), 0}, {P(3, D), 90}, END)};
static const fm_step_t SPLIT[] = {
    AIM(LP_HOME, 3, P_ALGO, 3, "Turn ALGORITHM to 4: OP 3 bends both of the others.",
        "Two carriers with one modulator. They brighten and darken together.",
        {P_ALGO, 1}, {P(1, LEVEL), 108}, {P(1, R), 60}, {P(2, RATIO), X1}, {P(2, LEVEL), 84}, {P(2, R), 60}, {P(3, RATIO), X1}, {P(3, LEVEL), 66}, END),
    AIM(LP_EDIT, 2, P(2, RATIO), X5, "Move the second one up: OP 2's RATIO to x5.",
        "A peak over the note, almost a vowel. Singers' voices have peaks like this.", END),
    AIM(LP_EDIT, 1, P(1, FINE), -7, "OP 2 is back at x1. Turn OP 1's FINE to -7.",
        "Two voices slightly apart: one player became two. F33 VOWEL LEAD and F47 ACCORDION are built so.", {P(2, RATIO), X1}, {P(2, LEVEL), 108}, END)};
static const fm_step_t STACK[] = {
    AIM(LP_HOME, 1, P_ALGO, 4, "Turn ALGORITHM to 5: OP 3 bends OP 2, which bends OP 1.",
        "Harmonics of harmonics. The richest wiring, and the easiest to overdo.",
        {P_ALGO, 1}, {P(1, LEVEL), 112}, {P(2, RATIO), X1}, {P(2, LEVEL), 66}, {P(3, RATIO), X1}, {P(3, LEVEL), 48}, END),
    AIM(LP_EDIT, 3, P(3, LEVEL), 92, "Turn up OP 3, at the top of the stack.",
        "A small change up there is a big change down here.", END),
    AIM(LP_EDIT, 3, P(3, RATIO), X2, "OP 3's RATIO to x2.", "The whole tone shifted, though OP 1 and OP 2 never moved.", END),
    AIM(LP_HOME, 1, P_BRIGHT, 34, "Too much? On Home, turn BRIGHTNESS down: every index at once.",
        "Tamed, with its character kept. F28 METAL BASS is a stack too: try it there.", END)};
static const fm_step_t MOVING[] = {
    AIM(LP_LFO, 1, P_LFO_DEPTH, 52, "The LFO is a slow wave that moves something for you. Turn up DEPTH, KNOB 4.",
        "The pitch wavers: vibrato.",
        {P_ALGO, 1}, {P(1, LEVEL), 114}, {P(2, RATIO), X1}, {P(2, LEVEL), 76}, {P_LFO_RATE, 88}, {P_LFO_DEST, 0}, END),
    AIM(LP_LFO, 1, P_LFO_DEST, DEST_INDEX, "Point it at the INDEX with KNOB 2.",
        "Harmonics come and go: FM's own wah.", {P_LFO_DEPTH, 90}, END),
    AIM(LP_LFO, 1, P_LFO_RATE, 40, "Slow it right down: RATE, KNOB 3.", "One long sweep. Pads live on this.", END),
    AIM(LP_LFO, 1, P_LFO_WAVE, LFO_SH, "It is faster again. Turn the WAVE, KNOB 1, to S&H.",
        "A new random place each time: a restless robot.", {P_LFO_RATE, 96}, END),
    AIM(LP_LFO, 1, P_LFO_DEST, DEST_LEVEL, "Back to a sine. Now point it at the LEVEL.",
        "The volume pulses: tremolo. F29 VIBRAPHONE has it, as the real one does.", {P_LFO_WAVE, 0}, {P_LFO_DEPTH, 110}, {P_LFO_RATE, 90}, END)};
static const fm_step_t DRUMS[] = {
    AIM(LP_EDIT, 1, P(1, FIXED), 1, "A drum has its own pitch. Hold SEL and turn KNOB 1, so OP 1 is FIXED. Play up and down.",
        "Every key gives the same pitch now.",
        {P_ALGO, 1}, {P(1, LEVEL), 122}, {P(1, HZ), 62}, {P(1, D), 88}, {P(1, S), 0}, {P(1, R), 60}, {P(2, D), 24}, {P(2, S), 0}, {P(3, D), 44}, {P(3, S), 0}),
    AIM(LP_EDIT, 1, P(1, HZ), 32, "Turn KNOB 1 down to 76 Hz. Headphones help: a small speaker loses this.",
        "Low enough to feel: the body of a kick.", END),
    AIM(LP_ENV, 1, P(1, D), 58, "Shorten it: DECAY down.", "A thump. Now it needs a beater.", END),
    AIM(LP_EDIT, 2, P(2, LEVEL), 100, "OP 2's envelope is over in a flash. Turn up its LEVEL.",
        "A click at the front, then the body. That is a kick drum.", {P(2, RATIO), X3}, END),
    AIM(LP_HOME, 3, P_FEEDBACK, 127, "OP 3 has joined in. Turn FEEDBACK all the way up.",
        "A burst of noise on top: you have made a snare. F41 to F44 are a small drum kit.", {P(3, LEVEL), 100}, {P(3, RATIO), X5}, {P(1, HZ), 52}, END)};
static const fm_step_t FINISH[] = {
    AIM(LP_DLY, 1, P_DLY_MIX, 58, "Now the space around it. Turn up DELAY, KNOB 2, and play short notes.",
        "Echoes, left then right.", {P_DLY_MIX, 0}, {P_REV_MIX, 0}, {P_CHORUS, 0}, {P_DLY_TIME, 64}, {P(1, D), 46}, {P(3, D), 46}, {P(1, R), 30}, {P(3, R), 30}, END),
    AIM(LP_DLY, 1, P_DLY_TIME, 120, "Move them apart: DLY TIME, KNOB 1.", "Slow echoes leave room to play between.", END),
    AIM(LP_DLY, 1, P_CHORUS, 2, "Set CHORUS, KNOB 3, to II.", "A moving copy beside the first: wide and lush.", {P_DLY_MIX, 0}, {P(2, RATIO), X1}, {P(2, LEVEL), 84}, {P(2, D), 90}, {P(1, D), 96}, END),
    AIM(LP_REV, 1, P_REV_MIX, 72, "Turn up REVERB, KNOB 2.", "The sound has a place to be.", {P_CHORUS, 0}, {P_REV_SIZE, 30}, {P(1, D), 46}, END),
    AIM(LP_REV, 1, P_REV_SIZE, 116, "Now REV SIZE, KNOB 1: from a room to a hall.", "Longer to fade. Big rooms suit few notes.", END),
    AIM(LP_HOME, 1, P_GAIN, 92, "Last, OUTPUT, KNOB 4. Set your sounds to match each other's loudness.",
        "Quieter, same tone. An even bank is a pleasure to play.", {P_REV_MIX, 40}, {P_GAIN, 108}, {P(1, D), 80}, END),
    FIX("Someone broke TUBE BELL. PLAY has the real one. Mend it by ear, then OCT+ checks.",
        "Mended. You heard what was wrong, and knew where to go.", 6, {P(2, RATIO), X2}, {P(2, LEVEL), 30}, END),
    FIX("BRASS STACK lost its swell and its edge. PLAY, mend it, OCT+ checks.",
        "That is the course. F38 WIDE SKY is three sines and the effects. Make something of your own now.", 9, {P(2, A), 0}, {P(3, LEVEL), 0}, {P(2, LEVEL), 36}, END)};

#define CH(t, a, b, s) {t, a, b, sizeof s / sizeof s[0], s}
static const fm_chapter_t C[FM_CHAPTERS] = {
    CH("GETTING AROUND", "The panel, and how this synth talks to you.", 2, AROUND),
    CH("ADDING SINES", "Three plain waves, side by side.", 0, ADDING),
    CH("THE INDEX", "One wave bends another: where FM begins.", 0, INDEX_),
    CH("RATIOS IN TUNE", "Brass, clarinet and tines, from one knob.", 0, TUNED),
    CH("BELLS", "Ratios that clash on purpose.", 0, BELLS),
    CH("LOUDNESS IN TIME", "Attack, decay, sustain, release.", 0, LOUD),
    CH("BRIGHTNESS IN TIME", "The envelope that makes FM sound alive.", 0, BRIGHT),
    CH("TOUCH AND GLIDE", "Velocity, mono and sliding.", 0, TOUCH),
    CH("FEEDBACK AND WAVES", "One operator: sine, saw, then noise.", 0, FEEDBACK),
    CH("TWO INTO ONE", "Algorithm 3: two modulators, one voice.", 0, YSUM),
    CH("ONE INTO TWO", "Algorithm 4: one modulator, two voices.", 0, SPLIT),
    CH("THE STACK", "Algorithm 5: harmonics of harmonics.", 0, STACK),
    CH("MOVEMENT", "Vibrato, wah, tremolo and a robot.", 0, MOVING),
    CH("DRUMS", "Fixed pitch, short envelopes, noise.", 0, DRUMS),
    CH("FINISHING", "Space, level, and two sounds to mend by ear.", 1, FINISH)};
const fm_chapter_t *fm_chapter(uint32_t c) { return &C[c < FM_CHAPTERS ? c : 0u]; }

static void puts_in(patch_t *p, const fm_step_t *s)
{
    uint32_t i;
    for (i = 0; i < sizeof s->put / sizeof s->put[0] && s->put[i].p != 255u; i++)
        fm_param_set(p, s->put[i].p, s->put[i].v);
}
void fm_lesson_state(uint32_t c, uint32_t s, patch_t *start, patch_t *target)
{
    const fm_chapter_t *h = fm_chapter(c);
    const fm_step_t *t = &h->s[s < h->n ? s : 0u];
    uint32_t i;
    if (t->type == LS_FIX) {
        fm_patch_factory(t->act, start);
        *target = *start;
        puts_in(start, t);
    } else {
        fm_patch_factory(h->base, start);
        for (i = 0; &h->s[i] < t; i++) {
            puts_in(start, &h->s[i]);
            if (h->s[i].type == LS_TARGET)
                fm_param_set(start, h->s[i].to.p, h->s[i].to.v);
        }
        puts_in(start, t);
        *target = *start;
        if (t->type == LS_TARGET)
            fm_param_set(target, t->to.p, t->to.v);
    }
    fm_patch_seal(start);
    fm_patch_seal(target);
}
int32_t fm_lesson_slack(uint32_t id)
{
    const fm_param_t *q = fm_param(id);
    return id < P_ALGO && id % OP_N == OP_RATIO ? 0 : q->min < 0 ? 1 : q->max - q->min < 10 ? 0 : 3;
}
