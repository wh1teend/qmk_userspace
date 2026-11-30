#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds every bkboot app listed in bkboot-targets.json and audits it.
set -eu

fail() {
    printf 'QMK build: %s\n' "$*" >&2
    exit 1
}

command -v qmk >/dev/null 2>&1 || fail 'qmk CLI not found on PATH; install QMK CLI and its firmware toolchain.'
command -v jq >/dev/null 2>&1 || fail 'jq not found on PATH.'
userspace=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
checkout=${QMK_BUILD_CHECKOUT:-${QMK_HOME:-}}
[ -n "$checkout" ] || fail 'set QMK_BUILD_CHECKOUT or QMK_HOME to a compatible QMK firmware checkout.'
[ -f "$checkout/Makefile" ] && [ -f "$checkout/quantum/keycodes.h" ] && [ -f "$checkout/lib/python/qmk/cli/__init__.py" ] ||
    fail "not a QMK firmware checkout: $checkout"

# The QMK launcher prefers its current checkout over a globally configured qmk_home.
CDPATH= cd -- "$checkout"
export QMK_HOME="$PWD" QMK_USERSPACE="$userspace"
jq -r '.[] | "\(.keyboard) \(.keymap)"' "$userspace/bkboot-targets.json" | while read -r keyboard keymap; do
    qmk compile -j 1 -kb "$keyboard" -km "$keymap" -e "BUILD_DIR=$userspace/.build"
    sh "$userspace/scripts/audit-bkboot-elf.sh" "$userspace/.build/$(printf '%s' "$keyboard" | tr / _)_$keymap.elf"
done
