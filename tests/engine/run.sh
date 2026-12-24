#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The engine's tests on this computer: tests/engine/run.sh [OUTDIR]  (WAVs of the factory sounds go to OUTDIR)
set -e
cd "$(dirname "$0")/../.."
OUT="${1:-build/engine}"; mkdir -p "$OUT"
F="-O2 -ffp-contract=off -Wall -Wextra -Ibase/include -Iapp/dsp"
for f in fm_patch fm_engine fm_fx fm_coach fm_ear fm_lessons fm_gen; do
    [ -f app/dsp/$f.c ] && ${CC:-cc} -std=c99 $F -Werror -Wdouble-promotion -Wno-unused-function -c app/dsp/$f.c -o "$OUT/$f.o"
done
${CC:-cc} -std=gnu11 $F -Wno-misleading-indentation -o "$OUT/test_engine" tests/engine/test_engine.c "$OUT"/fm_*.o -lm -lpthread
"$OUT/test_engine" "$OUT"
${CC:-cc} -std=gnu99 $F -o "$OUT/test_coach" tests/engine/test_coach.c "$OUT"/fm_patch.o "$OUT"/fm_coach.o -lm
"$OUT/test_coach" "$OUT/coach.txt"
${CC:-cc} -std=gnu11 $F -Wno-misleading-indentation -o "$OUT/test_ear" tests/engine/test_ear.c "$OUT"/fm_*.o -lm
"$OUT/test_ear"
${CC:-cc} -std=gnu11 $F -Wno-misleading-indentation -o "$OUT/test_lessons" tests/engine/test_lessons.c "$OUT"/fm_*.o -lm
"$OUT/test_lessons"
${CC:-cc} -std=gnu11 $F -Wno-misleading-indentation -o "$OUT/test_gen" tests/engine/test_gen.c "$OUT"/fm_*.o -lm
"$OUT/test_gen"
${CC:-cc} -std=gnu11 $F -Wno-misleading-indentation -o "$OUT/test_bank" tests/engine/test_bank.c "$OUT"/fm_*.o -lm
"$OUT/test_bank"
