#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The version docs/release-notes.md is about (its heading: # FM 101 X.Y[.Z][-suffix]), which the release takes
v=$(sed -n 's/^# FM 101 //p' "$(dirname "$0")/../docs/release-notes.md" | head -n 1)
echo "$v" | grep -qE '^[0-9]{1,2}\.[0-9]{1,2}(\.[0-9]{1,2})?(-[A-Za-z0-9]+)?$' || { echo "docs/release-notes.md: not a version: $v" >&2; exit 1; }
echo "$v"
