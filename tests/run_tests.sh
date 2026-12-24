#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Every test that runs without an FM-1. Exit 0: all passed.
set -e
cd "$(dirname "$0")/.."
tests/engine/run.sh build/engine
FM1B_TOOLCHAIN= python3 base/tools/build.py app --host >build/host.log 2>&1 || { grep -E 'error|build:' build/host.log; exit 1; }
for t in basic quiet trainer lessons; do
    mkdir -p "build/$t"
    out=$(app/build/host/fm-101_host "app/tests/$t.txt" "build/$t" 2>&1) || { echo "$out" | grep '^FAIL'; exit 1; }
    echo "simulator, $t: $(echo "$out" | grep -c '^  ok') checks passed"
done
if command -v node >/dev/null 2>&1 && [ -f app/build/emu/app.wasm ]; then
    node tests/emu_smoke.mjs app/build/emu/app.wasm | tail -1
fi
