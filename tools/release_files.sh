#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
# On GitHub's Ubuntu runner: what the build needs, the build, and everything a release has, in rel/. The release (built and
# signed by The Firmware Hub's shared builder, .github/workflows/release.yml) and every push's tests run this same file.
#   tools/release_files.sh [VERSION]          (none: a development build)
set -euo pipefail
cd "$(dirname "$0")/.."
git submodule update --init --recursive           # (the shared builder checks out without them)
sudo apt-get update -qq
sudo apt-get install -y -qq clang lld wasi-libc libclang-rt-18-dev-wasm32 libfribidi0
python3 -c "from PIL import features; assert features.check('raqm'), 'Pillow without raqm: the fonts would differ'"
tc=$(tools/setup_open_tc.sh)                      # the compiler, pinned by its SHA-256 in tools/pi32v2.lock
export "$tc"
echo "$tc" >> "$GITHUB_ENV"                       # (for the tests, a step of their own)
(cd tests/web && npm install --no-save --ignore-scripts --no-audit --no-fund --silent puppeteer-core@26.1.0)

rm -rf site rel
if [ $# -gt 0 ]; then
    V="$1"; ./build.sh --release "$V"
else
    V=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' app/app.h); ./build.sh
fi
for f in "site/FM 101 Emulator.html" "site/FM 101 Guide.html" "site/FM 101 Installer.html" site/FM-101.mcpb site/fm-101.fwsc app/build/emu/app.wasm; do
    [ -s "$f" ] || { cat build/web.log; echo "not built: $f"; exit 1; }
done
python3 tools/make_site.py "$V"                   # (that the web page can be made of them)

L="rel/FM-101-$V/licences"
mkdir -p "$L"
cp site/* "rel/FM-101-$V/"
cp LICENSE "$L/LICENSE-fm-101.txt"
cp base/LICENSE "$L/LICENSE-fm1-base.txt"
cp base/NOTICE "$L/NOTICE-fm1-base.txt"
cp base/bsp/LICENSE "$L/LICENSE-felucca-bsp.txt"
cp base/LICENSES/Apache-2.0.txt "$L/Apache-2.0-AC79-SDK-files.txt"
{ echo "source: ${GITHUB_REPOSITORY:-} $(git rev-parse HEAD)"; tools/compiler_version.sh; } > "$L/built-with.txt"
(cd rel && zip -q -r "FM-101-$V.zip" "FM-101-$V" && rm -r "FM-101-$V")
cp "site/FM 101 Installer.html" "rel/FM-101-$V-Installer.html"
cp site/FM-101.mcpb app/build/firmware.json rel/
cp site/fm-101.fwsc "rel/fm-101-$V.fwsc"
ls -l rel
