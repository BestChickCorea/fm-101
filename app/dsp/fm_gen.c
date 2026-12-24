/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the rhythm generator (fm_gen.h). */
#include "fm_gen.h"

static const gen_param_t P[GEN_NP] = {
    {"GENERATOR", 0, 3, 0}, {"TEMPO", 40, 240, 110},
    {"PATTERN", 0, 4, 0}, {"RATE", 0, 5, 3}, {"OCTAVES", 0, 3, 0}, {"GATE", 1, 16, 8},
    {"CHORDS", 0, 7, 0}, {"VOICING", 0, 3, 0}, {"RHYTHM", 0, 5, 1}, {"KEY", 0, 11, 0},
    {"STEPS", 1, 16, 8}, {"HITS", 0, 16, 3}, {"ROTATE", 0, 15, 0}, {"RATE", 0, 5, 3},
    {"LENGTH", 2, 16, 8}, {"CHANGE", 0, 16, 2}, {"RANGE", 0, 2, 1}, {"RATE", 0, 5, 1}};
static const char *const MODE[GEN_MODES] = {"ARP", "CHORDS", "EUCLID", "TURING"};
static const char *const RATE[6] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const float BEATS[6] = {1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};
static const char *const PAT[5] = {"UP", "DOWN", "UP-DOWN", "RANDOM", "AS PLAYED"};
static const char *const PROG[8] = {"POP", "JAZZ", "ROCK", "DOO-WOP", "EPIC", "MINOR", "SAD POP", "BLUES"};
static const char *const VOICE[4] = {"TRIAD", "SEVENTH", "OPEN", "POWER"};
static const char *const RHY[6] = {"WHOLE", "HALF", "QUARTER", "EIGHTHS", "OFFBEAT", "PUSH"};
static const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* the progressions: each chord's root over the key, and whether it is minor */
static const uint8_t ROOT[8][12] = {{0, 7, 9, 5}, {2, 7, 0, 0}, {0, 5, 7, 7}, {0, 9, 5, 7}, {0, 8, 3, 10}, {0, 5, 7, 0}, {9, 5, 0, 7},
                                    {0, 0, 0, 0, 5, 5, 0, 0, 7, 5, 0, 7}};
static const uint8_t MINOR[8][12] = {{0, 0, 1, 0}, {1, 0, 0, 0}, {0}, {0, 1, 0, 0}, {1, 0, 0, 0}, {1, 1, 1, 1}, {1, 0, 0, 0}, {0}};
static const uint8_t RMASK[6] = {0x01, 0x11, 0x55, 0xFF, 0xAA, 0x49};    /* which of a bar's eighths begin the chord */
static const uint8_t RLEN[6] = {8, 4, 2, 1, 1, 3};                       /* and how many it lasts */
static const uint8_t PENT[5] = {0, 2, 4, 7, 9};

const gen_param_t *gen_param(uint32_t k) { return &P[k < GEN_NP ? k : 0u]; }
void gen_defaults(uint8_t *p)
{
    uint32_t i;
    for (i = 0; i < GEN_NP; i++)
        p[i] = P[i].def;
}
int gen_valid(const uint8_t *p)
{
    uint32_t i;
    for (i = 0; i < GEN_NP; i++)
        if (p[i] < P[i].lo || p[i] > P[i].hi)
            return 0;
    return 1;
}

/* ---- words ---- */
static char *s_(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *n_(char *d, uint32_t v)     /* 0 .. 999 */
{
    if (v >= 100u) *d++ = (char)('0' + v / 100u % 10u);
    if (v >= 10u) *d++ = (char)('0' + v / 10u % 10u);
    *d++ = (char)('0' + v % 10u);
    *d = 0;
    return d;
}
void gen_text(uint32_t k, int32_t v, char *t)
{
    const uint32_t u = (uint32_t)v;
    switch (k) {
    case GEN_MODE: s_(t, MODE[u & 3u]); break;
    case GEN_TEMPO: s_(n_(t, u), " BPM"); break;
    case GA_PAT: s_(t, PAT[u % 5u]); break;
    case GA_RATE: case GE_RATE: case GT_RATE: s_(t, RATE[u % 6u]); break;
    case GA_GATE: case GT_CHANGE: s_(n_(t, (u * 100u + 8u) / 16u), "%"); break;
    case GA_OCT: case GT_RANGE: s_(n_(t, u + 1u), " OCT"); break;
    case GC_PROG: s_(t, PROG[u & 7u]); break;
    case GC_VOICE: s_(t, VOICE[u & 3u]); break;
    case GC_RHY: s_(t, RHY[u % 6u]); break;
    case GC_KEY: s_(t, NOTE[u % 12u]); break;
    default: n_(t, u); break;
    }
}
void gen_coach(const uint8_t *p, uint32_t k, char d[113])
{
    static const char *const M[4] = {"The chord you hold, one note at a time.", "Chords by themselves, in the key you press.",
                                     "Hits spread as evenly as they go over a row of steps.", "A melody that loops, and changes a little as it goes."};
    static const char *const PT[5] = {"Lowest first, then climbing. Over and over.", "Highest first, then falling.", "Up and back down, so it swings like a wave.",
                                      "Any note of the chord, never knowing which. Good for shimmer.", "In the order you pressed them: the order is the tune."};
    static const char *const RT[6] = {"One note a beat: room to hear each envelope.", "Two notes a beat.", "Three notes a beat: a rolling triplet.", "Four notes a beat: the classic pulse.",
                                      "Six notes a beat: fast triplets.", "Eight notes a beat: nearly a texture. Short decays keep it clear."};
    static const char *const PG[8] = {"behind countless pop songs.", "the turn at the heart of jazz.", "three chords and the truth.", "the 1950s.", "film trailers.", "every one of them minor.",
                                      "the pop one, begun in the dark.", "twelve bars of it, round and round."};
    static const char *const VC[4] = {"Three notes, close together: plain and clear.", "A fourth note on top: richer, a little jazzy. FM bells may get crowded.",
                                      "Spread wide, with a low root: big, and easy on the ear.", "Root, fifth and octave. Neither major nor minor, so it takes a lot of index."};
    static const char *const RH[6] = {"One long chord a bar. Listen to how the sound changes while it holds.", "Two a bar: slow and steady.", "On every beat.", "Twice a beat: a steady drive.",
                                      "Between the beats: it lifts, like house or ska.", "Three hits that lean ahead of the beat."};
    const uint32_t v = p[k], st = p[GE_STEPS], h = p[GE_HITS] < st ? p[GE_HITS] : st;
    char t[8];
    uint32_t i;
    *d = 0;
    switch (k) {
    case GEN_MODE: s_(d, M[v & 3u]); return;
    case GEN_TEMPO: s_(d, v < 70u ? "Slow: time for long decays and big rooms." : v < 100u ? "An easy walk." : v < 130u ? "Dancing speed." : v < 175u ? "Fast: short envelopes keep it clear." : "Very fast. Notes begin to blur."); return;
    case GA_PAT: s_(d, PT[v % 5u]); return;
    case GA_RATE: case GE_RATE: case GT_RATE: s_(d, RT[v % 6u]); return;
    case GA_OCT: s_(v ? s_(n_(s_(d, "The chord climbs through "), v + 1u), " octaves. High notes keep less index, so they stay clean.") : d, v ? "" : "Just the notes you hold."); return;
    case GA_GATE: s_(d, v <= 3u ? "Barely touched: you hear the attack and the release, and little between." : v <= 9u ? "Short, with a gap after each note. Turn up RELEASE to fill it."
                       : v < 16u ? "Long notes, nearly joined: sustain is heard now." : "Each note lasts until the next one."); return;
    case GC_PROG:
        if (gen_prog_len(p) == 4u) {
            for (i = 0; i < 4u; i++)
                gen_chord_name(p, i, t), d = s_(s_(d, t), i < 3u ? ", " : ": ");
        }
        s_(d, PG[v & 7u]);
        return;
    case GC_VOICE: s_(d, VC[v & 3u]); return;
    case GC_RHY: s_(d, RH[v % 6u]); return;
    case GC_KEY: s_(s_(s_(d, "Home is "), NOTE[v % 12u]), ". The same song, higher or lower. While it plays, a key sets this too."); return;
    case GE_STEPS: s_(n_(s_(d, "It repeats after "), st), st == 8u || st == 16u ? " steps: in line with the beat." : st == 1u ? " step." : st % 4u == 0u ? " steps: still in line with the beat." : " steps, so it slides against the beat."); return;
    case GE_HITS:
        if (!h) s_(d, "No hits: silence.");
        else if (h == st) s_(d, "Every step is a hit: a straight run.");
        else if (h == 3u && st == 8u) s_(d, "3 in 8: the tresillo, from Cuba to New Orleans to pop.");
        else if (h == 5u && st == 8u) s_(d, "5 in 8: the cinquillo. Busy, and it still swings.");
        else if (h == 4u && st == 16u) s_(d, "4 in 16: four on the floor.");
        else if (h == 5u && st == 16u) s_(d, "5 in 16: close to a bossa nova.");
        else s_(n_(s_(n_(d, h), " hits in "), st), st % h ? ", as even as they go. The uneven gaps make the groove." : ", exactly even: a plain pulse.");
        return;
    case GE_ROT: if (v % st) s_(n_(s_(d, "The same rhythm, begun "), v % st), v % st == 1u ? " step later. The accent moves." : " steps later. The accent moves."); else s_(d, "It begins on a hit."); return;
    case GT_LEN: s_(n_(s_(d, "A loop of "), v), v < 6u ? " notes: a short, catchy figure." : v < 11u ? " notes: a phrase." : " notes: long enough to forget where it began."); return;
    case GT_CHANGE: s_(d, !v ? "Locked: the same melody every time. Found a good one? Leave it here." : v <= 3u ? "A note changes now and then. It drifts, and stays familiar."
                         : v < 7u ? "It keeps rewriting itself. Turn it to 0 to catch one you like." : v < 10u ? "Close to pure chance: nothing is remembered."
                         : v < 16u ? "It leans towards turning itself inside out." : "Every note flips: inside out one time, back the next."); return;
    case GT_RANGE: s_(d, !v ? "All within one octave: a hum." : v == 1u ? "Two octaves: a singable tune." : "Three octaves: it leaps."); return;
    default: return;
    }
}

/* ---- what to play ---- */
uint32_t gen_arp_list(const gen_t *g, const uint8_t *p, uint8_t out[GEN_LIST])
{
    uint8_t s[GEN_HOLD];
    uint32_t n = g->nheld < GEN_HOLD ? g->nheld : GEN_HOLD, i, j, o, k = 0;
    for (i = 0; i < n; i++)
        s[i] = g->held[i];
    if (p[GA_PAT] != 4u)                 /* low to high, unless it is as played */
        for (i = 1; i < n; i++)
            for (j = i; j && s[j - 1u] > s[j]; j--) {
                const uint8_t x = s[j];
                s[j] = s[j - 1u], s[j - 1u] = x;
            }
    for (o = 0; o <= p[GA_OCT]; o++)
        for (i = 0; i < n; i++)
            if (k < GEN_LIST && s[i] + 12u * o < 128u)
                out[k++] = (uint8_t)(s[i] + 12u * o);
    if (p[GA_PAT] == 1u)
        for (i = 0; i < k / 2u; i++) {
            const uint8_t x = out[i];
            out[i] = out[k - 1u - i], out[k - 1u - i] = x;
        }
    else if (p[GA_PAT] == 2u)            /* and back, without playing the ends twice */
        for (i = k; i > 2u && k < GEN_LIST; i--)
            out[k++] = out[i - 2u];
    return k;
}
int gen_euclid_hit(uint32_t i, uint32_t steps, uint32_t hits, uint32_t rot)
{
    if (!steps || !hits)
        return 0;
    return (i + steps - rot % steps) % steps * hits % steps < hits;
}
uint32_t gen_prog_len(const uint8_t *p) { return p[GC_PROG] == 7u ? 12u : 4u; }
void gen_chord_name(const uint8_t *p, uint32_t c, char out[8])
{
    const uint32_t g = p[GC_PROG] & 7u;
    s_(s_(out, NOTE[(p[GC_KEY] + ROOT[g][c]) % 12u]), MINOR[g][c] ? "m" : "");
}
uint32_t gen_chord_notes(const uint8_t *p, uint32_t c, uint8_t out[4])
{
    const uint32_t g = p[GC_PROG] & 7u, mi = MINOR[g][c], r = 48u + p[GC_KEY] + ROOT[g][c], third = mi ? 3u : 4u;
    out[0] = (uint8_t)r, out[1] = (uint8_t)(r + third), out[2] = (uint8_t)(r + 7u);
    switch (p[GC_VOICE]) {
    case 1: out[3] = (uint8_t)(r + (mi || g == 7u || ROOT[g][c] == 7u ? 10u : 11u)); return 4;     /* the blues' and the fifth's are flat */
    case 2: out[0] = (uint8_t)(r - 12u), out[1] = (uint8_t)(r + 7u), out[2] = (uint8_t)(r + 12u + third); return 3;
    case 3: out[1] = (uint8_t)(r + 7u), out[2] = (uint8_t)(r + 12u); return 3;
    default: return 3;
    }
}
int gen_rhythm_hit(const uint8_t *p, uint32_t eighth) { return RMASK[p[GC_RHY] % 6u] >> (eighth & 7u) & 1u; }
int32_t gen_turing_note(const gen_t *g, const uint8_t *p, uint16_t reg)
{
    const uint32_t l = p[GT_LEN];
    uint32_t i, j = 0, v = 0, deg, oct = 0;
    for (i = 0; i < 8u; i++) {           /* eight bits of the loop, round it if it is shorter, so even two notes differ */
        v |= (uint32_t)(reg >> j & 1u) << i;
        if (++j >= l)
            j = 0;
    }
    /* (counted down, not divided: this is the audio interrupt, and a divide is a 64-bit multiply, which this chip can
     * get wrong beside a memory load: felucca-bsp docs/CPU.md. build.sh refuses one) */
    for (deg = v * 5u * (p[GT_RANGE] + 1u) >> 8; deg >= 5u; deg -= 5u)
        oct += 12u;
    return (int32_t)(g->root + oct + PENT[deg]);
}

/* ---- the main loop's side ---- */
void gen_chord(gen_t *g, int32_t note, int first)
{
    uint32_t i;
    if (first)
        g->nheld = 0;
    for (i = 0; i < g->nheld; i++)
        if (g->held[i] == note)
            return;
    if (g->nheld < GEN_HOLD) {
        g->held[g->nheld] = (uint8_t)note;       /* the note first, then the count that shows it */
        g->nheld++;
    }
    g->root = (uint8_t)note;
}
void gen_start(gen_t *g)
{
    if (!g->nheld) {                     /* nothing held yet: something to hear at once */
        gen_chord(g, 60, 1), gen_chord(g, 64, 0), gen_chord(g, 67, 0);
        g->root = 60;
    }
    g->due = 0;
    g->step = g->clock = 0;
    if (!g->reg)
        g->reg = 0x5A2Du;
    g->run = 1;
}

/* ---- the audio interrupt's side ---- */
static void end_note(gen_t *g, fm_t *e, uint32_t i)
{
    fm_note_off(e, g->on[i]);
    g->non--;
    g->on[i] = g->on[g->non], g->off_at[i] = g->off_at[g->non];
}
static void play(gen_t *g, fm_t *e, int32_t note, uint32_t len)
{
    uint32_t i, old = 0;
    if (note < 0 || note > 127)
        return;
    for (i = 0; i < g->non; i++)
        if (g->on[i] == note) {          /* the same again: the one before ends first */
            end_note(g, e, i);
            break;
        }
    if (g->non >= FM_VOICES) {           /* full: the one nearest its end goes */
        for (i = 1; i < g->non; i++)
            if ((int32_t)(g->off_at[i] - g->off_at[old]) < 0)
                old = i;
        end_note(g, e, old);
    }
    fm_note_on(e, note, 100);
    g->on[g->non] = (uint8_t)note;
    g->off_at[g->non++] = g->clock + (len ? len : 1u);
    g->last = (uint8_t)note;
    g->notes++;
}
static uint32_t rnd(gen_t *g) { g->rng = g->rng * 1664525u + 1013904223u; return g->rng >> 8; }
static void step(gen_t *g, fm_t *e, const uint8_t *p, uint32_t len)
{
    uint8_t s[GEN_LIST];
    uint32_t i, n;
    switch (p[GEN_MODE]) {
    case GEN_ARP:
        n = gen_arp_list(g, p, s);
        if (n)
            play(g, e, s[p[GA_PAT] == 3u ? rnd(g) % n : g->step % n], len * p[GA_GATE] / 16u);
        break;
    case GEN_CHORDS:                     /* a step is an eighth, a chord a bar */
        if (gen_rhythm_hit(p, g->step))
            for (i = 0, n = gen_chord_notes(p, (g->step >> 3) % gen_prog_len(p), s); i < n; i++)
                play(g, e, s[i], len * RLEN[p[GC_RHY] % 6u] * 7u / 8u);
        break;
    case GEN_EUCLID:
        if (gen_euclid_hit(g->step % p[GE_STEPS], p[GE_STEPS], p[GE_HITS], p[GE_ROT]))
            for (i = 0; i < g->nheld; i++)
                play(g, e, g->held[i], len / 2u);
        break;
    default: {
        const uint32_t l = p[GT_LEN];
        uint32_t bit = g->reg >> (l - 1u) & 1u;
        bit ^= rnd(g) % 16u < p[GT_CHANGE];
        g->reg = (uint16_t)(g->reg << 1 | bit);
        play(g, e, gen_turing_note(g, p, g->reg), len / 2u);
        break;
    }
    }
}
void gen_audio(gen_t *g, fm_t *e, const uint8_t *p, uint32_t frames)
{
    static const uint8_t AT[GEN_MODES] = {GA_RATE, 0, GE_RATE, GT_RATE};
    const uint32_t mode = p[GEN_MODE] & 3u;
    uint32_t i, len;
    float beat;
    if (!g->run) {
        while (g->non)
            end_note(g, e, 0);
        return;
    }
    beat = e->sr * 60.0f / (float)p[GEN_TEMPO] * (mode == GEN_CHORDS ? 0.5f : BEATS[p[AT[mode]] % 6u]);
    len = (uint32_t)beat;
    for (i = 0; i < g->non;)
        if ((int32_t)(g->off_at[i] - g->clock) <= 0)
            end_note(g, e, i);
        else
            i++;
    if (g->due <= 0) {
        step(g, e, p, len);
        g->step++;
        g->due += (int32_t)(beat * 256.0f);
    }
    g->due -= (int32_t)(frames << 8);
    g->clock += frames;
}
