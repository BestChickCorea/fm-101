/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the course. 15 chapters of short steps on the normal pages. A step's sound is worked out from its chapter's
 * (every earlier step done exactly), so any step can be opened, repeated or gone back to and always begins the same.
 * RULE: a new parameter isn't finished until a step teaches it (tests/engine/test_lessons.c counts). */
#pragma once
#include "fm_patch.h"
#define FM_CHAPTERS 15u
#define FM_STEPS_MAX 8u                  /* a chapter's progress is one byte */
#define FM_LESSON_TEXT 118u

enum { LS_LOOK, LS_TARGET, LS_DO, LS_FIX };                          /* read and play; reach a value; press something;
                                                                      * mend a factory sound by ear */
enum { DO_NONE, DO_KEY, DO_EDIT, DO_OP3, DO_COMPARE };
enum { LP_HOME, LP_EDIT, LP_ENV, LP_LFO, LP_DLY, LP_REV, LP_VOICE }; /* the panel's pages, in its order */
typedef struct { uint8_t p; int8_t v; } fm_put_t;                    /* p 255: the end */
typedef struct {
    uint8_t type, act, page, op;         /* op 0 .. 2: the operator in hand */
    const char *text, *done;             /* what to do; what you just heard */
    fm_put_t to;                         /* LS_TARGET: the value to reach */
    fm_put_t put[10];                    /* changes to the sound before the step */
} fm_step_t;
typedef struct { const char *title, *about; uint8_t base, n; const fm_step_t *s; } fm_chapter_t;

const fm_chapter_t *fm_chapter(uint32_t c);
/* the sound a step begins with, and the one it is after (LS_FIX: the factory sound as it should be) */
void fm_lesson_state(uint32_t c, uint32_t s, patch_t *start, patch_t *target);
int32_t fm_lesson_slack(uint32_t id);    /* how near counts: 0 for switches and ratios */
