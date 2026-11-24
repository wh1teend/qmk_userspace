// SPDX-License-Identifier: GPL-2.0-or-later
#include "via_custom_values.h"

#include "usb_descriptor.h"
#include "via.h"

#ifdef BKBOOT_ENABLE
#    include "bootloader.h"
#    include "deferred_exec.h"

static uint32_t reboot_to_bkboot(uint32_t trigger_time, void *cb_arg) {
    (void)trigger_time;
    (void)cb_arg;
    bootloader_jump();
    return 0;
}
#endif

_Static_assert(RAW_EPSIZE == 32, "Custom values require 32-byte raw HID reports");

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (length == 0) {
        return;
    }
    if (length == RAW_EPSIZE && data[1] == id_custom_channel) {
#ifdef BKBOOT_ENABLE
        if (data[2] == 0x80) {
            if (data[0] == id_custom_get_value) {
                data[3] = 'B';
                data[4] = 'K';
                data[5] = 'B';
                data[6] = 1;
            } else if (data[0] != id_custom_set_value || data[3] != 1 ||
                       defer_exec(100, reboot_to_bkboot, NULL) == INVALID_DEFERRED_TOKEN) {
                // The delay lets VIA send the reply before USB disconnects.
                data[0] = id_unhandled;
            }
            return;
        }
#endif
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
