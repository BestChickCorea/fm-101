/* SPDX-License-Identifier: MPL-2.0 */
/* The lessons as JSON (app/dsp/fm_lessons.c), for the assistant: its hints follow it, and check_lessons walks it. Each
 * chapter's steps: type (LS_*), act (DO_*), page (the panel's PG_*), operator (0 .. 2), the words, the target (the
 * control's number in app/remote.inc, its value, and how near counts), allow (the controls the step leaves free: null is
 * all), and for a sound to mend, the factory patch it is and what was changed in it.
 * Built and run by tools/make_lessons_json.sh; its output is tools/fm101-mcp/lessons.json. */
#include <stdio.h>
#include "fm_lessons.h"

static void str(const char *s)
{
    putchar('"');
    for (; *s; s++) {
        if (*s == '"' || *s == '\\')
            putchar('\\');
        putchar(*s);
    }
    putchar('"');
}

int main(void)
{
    static const char *const TYPE[] = {"look", "target", "do", "mend"}, *const ACT[] = {"", "key", "edit", "op3", "compare"};
    unsigned c, s, i, n;
    printf("{\"chapters\":[");
    for (c = 0; c < FM_CHAPTERS; c++) {
        const fm_chapter_t *h = fm_chapter(c);
        printf("%s\n{\"title\":", c ? "," : "");
        str(h->title);
        printf(",\"about\":");
        str(h->about);
        printf(",\"steps\":[");
        for (s = 0; s < h->n; s++) {
            const fm_step_t *t = &h->s[s];
            patch_t from, to;
            fm_lesson_state(c, s, &from, &to);
            printf("%s\n {\"type\":\"%s\",\"page\":%u,\"op\":%u,\"text\":", s ? "," : "", TYPE[t->type], t->page, t->op);
            str(t->text);
            printf(",\"done\":");
            str(t->done);
            if (t->type == LS_DO)
                printf(",\"act\":\"%s\"", ACT[t->act]);
            if (t->type == LS_TARGET)
                printf(",\"target\":{\"p\":%u,\"v\":%d,\"near\":%d,\"from\":%d},\"allow\":[%u]", t->to.p, t->to.v,
                       (int)fm_lesson_slack(t->to.p), (int)fm_param_get(&from, t->to.p), t->to.p);
            else
                printf(",\"allow\":null");
            if (t->type == LS_FIX) {
                printf(",\"factory\":%u,\"changed\":[", t->act);
                for (i = n = 0; i < P_N; i++)
                    if (fm_param_get(&from, i) != fm_param_get(&to, i))
                        printf("%s{\"p\":%u,\"v\":%d,\"from\":%d}", n++ ? "," : "", i, (int)fm_param_get(&to, i), (int)fm_param_get(&from, i));
                printf("]");
            }
            printf("}");
        }
        printf("]}");
    }
    printf("\n]}\n");
    return 0;
}
