# SPDX-License-Identifier: GPL-2.0-or-later
include $(MODULE_PATH_OS_PROFILE)/../via_custom_values.mk
OS_DETECTION_ENABLE = yes

# Do not serialize session remaps with other QMK keymap configuration writes.
EXTRALDFLAGS += -Wl,--wrap=eeconfig_update_keymap -Wl,--wrap=process_magic
