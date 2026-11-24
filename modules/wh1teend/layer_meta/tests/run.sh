#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
stubs=$(mktemp -d)
trap 'rm -rf "$stubs"' EXIT

# The test translation unit supplies the QMK APIs used by the module and dispatcher.
for header in action_layer.h community_modules.h dynamic_keymap.h eeconfig.h raw_hid.h timer.h usb_descriptor.h via.h; do
    touch "$stubs/$header"
done

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$stubs" "$here/test_layer_meta.c" -o "$stubs/test_layer_meta"
"$stubs/test_layer_meta"
