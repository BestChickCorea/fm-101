/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: sound cues, short quiet tones for what the screen shows (settings: SOUND CUES, off unless you turn it on).
 * Part of app.c. cue() asks, from the main loop; cue_mix() plays, in the audio interrupt, after the synth and under it.
 * All of them lie above 400 Hz, where the FM-1's own speaker plays. Each tone starts and ends at zero, so none clicks. */
enum { CUE_NONE, CUE_DONE, CUE_STAR, CUE_MISS, CUE_SAVED, CUE_ZOOM, CUE_MID, CUE_END, CUE_N };
enum { CUES_OFF, CUES_MOMENTS, CUES_ALL, CUES_MODES };           /* MOMENTS: not the two of the knobs */
#define CUE_NOTES 3u
#define CUE_LEVEL 0.10f
typedef struct { uint16_t hz[CUE_NOTES], ms; } cue_t;
static const cue_t CUE[CUE_N] = {
    [CUE_DONE] = {{880, 1319, 0}, 90},           /* up: a step done */
    [CUE_STAR] = {{880, 1109, 1319}, 110},       /* up, a whole chord: a star, or a sound mended */
    [CUE_MISS] = {{587, 494, 0}, 130},           /* down: not yet */
    [CUE_SAVED] = {{1175, 1175, 0}, 60},         /* twice the same: written, safe to switch off */
    [CUE_ZOOM] = {{988, 0, 0}, 80},
    [CUE_MID] = {{1760, 0, 0}, 22},              /* a tick: a knob at its middle */
    [CUE_END] = {{1047, 1047, 0}, 22}};          /* two: at its end */
static struct { volatile uint8_t ask; uint8_t kind, i, last; uint32_t asked; uint32_t at, len; float ph, step; } cues;   /* the interrupt's, but for ask, last and asked */

static int cue_quiet(void) { return !cues.ask && !cues.kind; }
static void cue_mix(float *l, float *r, uint32_t n)
{
    uint32_t k;
    if (cues.ask)                        /* the newest one: it begins at once */
        cues.kind = cues.ask, cues.ask = 0, cues.i = 0, cues.at = cues.len = 0;
    if (!cues.kind)
        return;
    for (k = 0; k < n; k++) {
        float x, a, e;
        if (cues.at >= cues.len) {       /* the next tone, or none */
            const cue_t *c = &CUE[cues.kind];
            if (cues.i >= CUE_NOTES || !c->hz[cues.i]) {
                cues.kind = CUE_NONE;
                return;
            }
            cues.len = (uint32_t)c->ms * 44u;
            cues.step = (float)c->hz[cues.i++] * (2.0f / 44117.647f);
            cues.at = 0, cues.ph = 0.0f;
        }
        a = (float)(cues.len - cues.at) / (float)cues.len;
        e = cues.at < 96u ? (float)cues.at * (1.0f / 96.0f) : 1.0f;
        x = cues.ph < 0.0f ? -cues.ph : cues.ph;
        x = 4.0f * cues.ph * (1.0f - x) * a * a * e * CUE_LEVEL;     /* (a parabola for a sine: near enough for this) */
        l[k] += x, r[k] += x;
        cues.ph += cues.step;
        if (cues.ph >= 1.0f)
            cues.ph -= 2.0f;
        cues.at++;
    }
}
