#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# tools/fm101-mcp/lessons.json from the lessons themselves (app/dsp/fm_lessons.c), so the assistant can't drift from them.
#   tools/make_lessons_json.sh            writes it
#   tools/make_lessons_json.sh --check    fails if it is not what the lessons say
set -e
cd "$(dirname "$0")/.."
mkdir -p build
cc -std=gnu99 -Wall -Werror -Iapp/dsp -Ibase/include tools/fm101-mcp/lessons_json.c app/dsp/fm_lessons.c app/dsp/fm_patch.c -lm -o build/lessons_json
if [ "${1:-}" = --check ]; then
    build/lessons_json | cmp -s - tools/fm101-mcp/lessons.json || {
        echo "tools/fm101-mcp/lessons.json is not what app/dsp/fm_lessons.c says: run tools/make_lessons_json.sh"; exit 1; }
    echo "lessons.json: matches the lessons"
else
    build/lessons_json > tools/fm101-mcp/lessons.json
    echo "lessons.json: $(wc -c < tools/fm101-mcp/lessons.json) bytes"
fi
