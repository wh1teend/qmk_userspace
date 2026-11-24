// SPDX-License-Identifier: GPL-2.0-or-later
#include "via_custom_values.h"

#include "usb_descriptor.h"
#include "via.h"

_Static_assert(RAW_EPSIZE == 32, "Custom values require 32-byte raw HID reports");

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (length == 0) {
        return;
    }
    if (length == RAW_EPSIZE && data[1] == id_custom_channel) {
#ifdef COMMUNITY_MODULE_LAYER_META_ENABLE
        if (layer_meta_via_custom_value(data)) {
            return;
        }
#endif
#ifdef COMMUNITY_MODULE_TEXT_SLOTS_ENABLE
        if (text_slots_via_custom_value(data)) {
            return;
        }
#endif
#ifdef COMMUNITY_MODULE_TAP_HOLD_ENABLE
        if (tap_hold_via_custom_value(data)) {
            return;
        }
#endif
#ifdef COMMUNITY_MODULE_OS_PROFILE_ENABLE
        if (os_profile_via_custom_value(data)) {
            return;
        }
#endif
    }
    data[0] = id_unhandled;
}
