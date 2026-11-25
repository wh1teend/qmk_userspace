// SPDX-License-Identifier: GPL-2.0-or-later
#include "via_custom_values.h"

#include "usb_descriptor.h"
#include "via.h"

_Static_assert(RAW_EPSIZE == WH1TEEND_REPORT_SIZE, "Custom values require a full raw HID report");
_Static_assert(id_custom_channel == WH1TEEND_VIA_CUSTOM_CHANNEL && id_custom_get_value == WH1TEEND_VIA_GET_CUSTOM && id_custom_set_value == WH1TEEND_VIA_SET_CUSTOM && id_unhandled == WH1TEEND_VIA_UNHANDLED, "QMK VIA custom header changed");

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (length == 0) {
        return;
    }
    if (length == WH1TEEND_REPORT_SIZE && data[1] == WH1TEEND_VIA_CUSTOM_CHANNEL) {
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
    data[0] = WH1TEEND_VIA_UNHANDLED;
}
