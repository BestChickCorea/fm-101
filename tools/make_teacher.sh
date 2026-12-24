#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# web/control/teacher.wasm: what the FM-1 says about each control (app/dsp/fm_coach.c, fm_gen.c, app/glo_words.h), for the page of controls.
# Run it after changing any of those words; tests/run_tests.sh fails until it is done. Needs what tools/wasi/emcc needs.
set -e
cd "$(dirname "$0")/.."
"${WASI_CC:-clang}" --target=wasm32-wasi --sysroot="${WASI_SYSROOT:-/usr}" -std=gnu99 -Os -Wall -Werror -ffunction-sections -mexec-model=reactor \
    -Iapp -Iapp/dsp -Ibase/include tools/teacher.c app/dsp/fm_coach.c app/dsp/fm_patch.c app/dsp/fm_gen.c -lm \
    -Wl,--gc-sections -Wl,--strip-all -Wl,-z,stack-size=16384 -o web/control/teacher.wasm
echo "teacher.wasm: $(wc -c < web/control/teacher.wasm) bytes"
