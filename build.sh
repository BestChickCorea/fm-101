#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# FM 101, all of it, into site/: the firmware package, the installer, the emulator, the guide and the assistant.
#   ./build.sh                       a development build (app.h's APP_VERSION)
#   ./build.sh --release 0.6-beta    a release: that version, and an identity of its own, higher each time
#   FM1B_OPEN_TC  pi32v2-llvm's bin/ (default ~/.pi32v2-llvm/current/bin)
#   AC79_SDK      the three JieLi SDK files (default: base/.toolchain/ac79-sdk, fetched if missing)
#   emcc          Emscripten, for the emulator; else clang with a WASI C library (tools/wasi/emcc)
#   node and npm  for the assistant, FM-101.mcpb
set -e
cd "$(dirname "$0")"
BASE_AT=cf3ad9c9e019ae550c8995db06b8b6182fc29bfb        # fm1-base, the commit Subtract 101 and Hivegrind FM1 use
OUT="${OUT:-site}"
SDK=cpu/wl82/tools/uboot.boot
PKG=app/build/fm-101.fwsc
unset FM_VERSION
if [ "${1:-}" = --release ]; then
    FM_VERSION="${2:?usage: ./build.sh --release X.Y[.Z][-suffix]}"
    export FM_VERSION                   # (the pages show it)
    PKG="app/build/fm-101-$FM_VERSION.fwsc"
elif [ $# -gt 0 ]; then
    echo "usage: ./build.sh [--release X.Y[.Z][-suffix]]"; exit 1
fi
if [ ! -f base/bsp/chip/fm1_cpu1.h ]; then
    echo "build.sh: fetching fm1-base"
    if [ -e .git ]; then
        git submodule update --init --recursive
    else                                                # a folder without git: the same commit, cloned
        git clone -q https://github.com/charlesvestal/fm1-base base
        git -C base checkout -q "$BASE_AT"
        git -C base submodule update -q --init --recursive
    fi
fi
TC="${FM1B_OPEN_TC:-$HOME/.pi32v2-llvm/current/bin}"
[ -x "$TC/clang" ] || { echo "build.sh: no pi32v2-llvm in $TC (https://github.com/jvitkauskas/pi32v2-llvm/releases; tested with pi32v2-23.1.8-4)"; exit 1; }
python3 -c "import PIL" 2>/dev/null || { echo "build.sh: Python needs Pillow: python3 -m pip install pillow (or use a virtual environment)"; exit 1; }
if [ ! -f "${AC79_SDK:-/none}/$SDK" ] && [ ! -f "base/.toolchain/ac79-sdk/$SDK" ] && [ ! -f "$HOME/fw-AC79_AIoT_SDK/$SDK" ]; then
    base/tools/setup_toolchain.sh --only ac79-sdk
fi
mkdir -p "$OUT" build/guide docs/img
python3 base/tools/build.py app --host "$@" >build/host.log 2>&1 || { tail -20 build/host.log; exit 1; }
app/build/host/fm-101_host app/tests/guide.txt build/guide >/dev/null
cp build/guide/screen-*.png docs/img/
rm -f app/build/fm-101*.fwsc            # (a build that fails must not leave the last one to be taken for it)
python3 base/tools/build.py app "$@" 2>&1 | tee build/device.log
[ -f "$PKG" ] || exit 1
if grep -q "64-bit multiplies inlined beside loads" build/device.log; then
    echo "build.sh: a 64-bit multiply beside memory loads (named above): on this chip it can leave a register a bit off."
    echo "          Put it in a noinline function of its own, or do without the divide (base/bsp/docs/CPU.md)"; exit 1
fi
python3 tools/make_installer.py "$PKG" "$OUT"
python3 tools/make_guide.py docs/guide.html "$OUT/FM 101 Guide.html"
cp "$PKG" "$OUT/fm-101.fwsc"
command -v emcc >/dev/null 2>&1 || PATH="$PWD/tools/wasi:$PATH"
if python3 base/tools/build.py app --web "$@" >build/web.log 2>&1; then
    python3 tools/make_emulator.py app/build/emu/app.wasm "$OUT/FM 101 Emulator.html"
else
    echo "build.sh: the emulator was not rebuilt (build/web.log says why; it needs Emscripten: brew install emscripten)"
fi
if command -v npm >/dev/null 2>&1; then
    tools/make_mcpb.sh "$OUT/FM-101.mcpb" || echo "build.sh: FM-101.mcpb was not rebuilt (npm could not fetch its USB MIDI package)"
else
    echo "build.sh: FM-101.mcpb was not rebuilt (it needs Node.js: brew install node)"
fi
