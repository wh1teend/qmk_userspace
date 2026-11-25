#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu

if [ "$#" -ne 1 ]; then
    echo "Usage: $0 /path/to/qmk_firmware" >&2
    exit 2
fi

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
stubs=$(mktemp -d)
trap 'rm -rf "$stubs"' EXIT

# The test translation unit supplies QMK's runtime API; use QMK's real keycodes.h.
for header in community_modules.h dynamic_keymap.h eeprom.h nvm_eeprom_eeconfig_internal.h nvm_eeprom_via_internal.h raw_hid.h usb_descriptor.h via.h; do
    touch "$stubs/$header"
done

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$stubs" -I"$1/quantum" "$here/test_text_slots.c" -o "$stubs/test_text_slots"
"$stubs/test_text_slots"
