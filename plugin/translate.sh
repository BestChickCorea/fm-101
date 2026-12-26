#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The browser emulator's app.wasm (the whole firmware, on fm1-base's simulated FM-1) as C, for the plugin. Each instance has
# memory of its own, so a project can hold as many FM 101s as it likes. Needs wabt 1.0.34 (Ubuntu 24.04's).
#   plugin/translate.sh app/build/emu/app.wasm OUT_DIR
set -e
mkdir -p "$2"
wasm2c "$1" -n fm101 -o "$2/firmware.c"                  # (not fm101.c: Windows and macOS take fm101.h for Fm101.h)
W=$(dirname "$(find /usr/share/wabt /usr/local/share/wabt -name wasm-rt-impl.c 2>/dev/null | head -n 1)")
cp "$W/wasm-rt-impl.c" "$W/wasm-rt-impl.h" "$2/"
cp "$(find /usr/include /usr/local/include -name wasm-rt.h 2>/dev/null | head -n 1)" "$2/"
sed "s/^\(static const wasm_rt_[a-z]*ref_t wasm_rt_[a-z]*ref_null_value\);/\1 = {0};/" "$2/wasm-rt.h" > "$2/h" && mv "$2/h" "$2/wasm-rt.h"        # (C++ asks for a value)
cp /usr/share/doc/wabt/copyright "$2/LICENSE-wabt.txt"
sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' "$(dirname "$0")/../app/app.h" > "$2/version.txt"
if [ -n "${FM_VERSION:-}" ]; then echo "$FM_VERSION" > "$2/version.txt"; fi
