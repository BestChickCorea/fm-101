#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Every test that runs without an FM-1. Exit 0: all passed.
set -e
cd "$(dirname "$0")/.."
tests/engine/run.sh build/engine
python3 tests/libc_check.py
tools/make_lessons_json.sh --check
FM1B_TOOLCHAIN= python3 base/tools/build.py app --host >build/host.log 2>&1 || { grep -E 'error|build:' build/host.log; exit 1; }
for t in basic quiet trainer lessons midi rhythm zoom cues computer; do
    mkdir -p "build/$t"
    out=$(app/build/host/fm-101_host "app/tests/$t.txt" "build/$t" 2>&1) || { echo "$out" | grep '^FAIL'; exit 1; }
    echo "simulator, $t: $(echo "$out" | grep -c '^  ok') checks passed"
done
if command -v node >/dev/null 2>&1 && [ -f app/build/emu/app.wasm ]; then
    node tests/emu_smoke.mjs app/build/emu/app.wasm | tail -1
    node tools/make_controls.mjs app/build/emu/app.wasm --check
    # the words and the places on the page of controls, and what the guide, the README and the assistant say of them
    node tests/teacher_check.mjs app/build/emu/app.wasm
    python3 tools/facts.py --check
    # the installer's Controls tab, in Chrome (npm install --no-save puppeteer-core in tests/web)
    if [ -d tests/web/node_modules/puppeteer-core ] && [ -f "site/FM 101 Installer.html" ]; then
        out=$(node tests/web/controls_page.mjs "site/FM 101 Installer.html" app/build/emu/app.wasm) || { echo "$out"; exit 1; }
        echo "$out" | tail -1
        # the emulator's page, and the same controls beside it
        out=$(node tests/web/emulator_page.mjs "site/FM 101 Emulator.html") || { echo "$out"; exit 1; }
        echo "$out" | tail -1
    elif [ -n "$CI" ]; then
        echo "no puppeteer-core: the Controls tab and the emulator's page were not tested"; exit 1
    fi
    # the assistant: every tool, over the real protocol, against the firmware itself, and all of its checks clean
    out=$(node tools/fm101-mcp/test_mcp.mjs app/build/emu/app.wasm) || { echo "$out"; exit 1; }
    echo "$out" | tail -1
    node tests/assistant_version.mjs app/build/emu/app.wasm
elif [ -n "$CI" ]; then
    echo "no node, or no app.wasm: the emulator's and the assistant's tests did not run"; exit 1
else
    echo "skipped: the emulator's and the assistant's tests (they need node and app/build/emu/app.wasm: ./build.sh)"
fi
