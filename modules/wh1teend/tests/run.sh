#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
stubs=$(mktemp -d)
trap 'rm -rf "$stubs"' EXIT

for hdr in action.h action_layer.h action_tapping.h argos.h community_modules.h eeconfig.h keyboard.h keycode_config.h os_detection.h usb_descriptor.h via.h; do
    touch "$stubs/$hdr"
done
printf '%s\n' '#define IS_QK_TAP_DANCE(code) ((code) >= 0x5700 && (code) <= 0x57ff)' > "$stubs/keycodes.h"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -Wno-unused-parameter -I"$stubs" -include "$here/qmk_stubs.h" \
    "$here/test_typing_profiles.c" "$here/../tap_hold/tap_hold.c" "$here/../os_profile/os_profile.c" "$here/../via_custom_values.c" -o "$stubs/test_typing_profiles"
"$stubs/test_typing_profiles"
