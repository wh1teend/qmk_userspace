// SPDX-License-Identifier: GPL-2.0-or-later
#include "via_custom_values.h"

#include "usb_descriptor.h"
#include "via.h"

// bkboot builds reboot into the signed updater; others into the RP2040 ROM bootloader.
#if defined(BKBOOT_ENABLE)
#    define WH1TEEND_BOOT_VIA_CAPABILITY WH1TEEND_BKBOOT_VIA_CAPABILITY
#elif defined(WH1TEEND_BOOTSEL_VIA_ENABLE)
#    define WH1TEEND_BOOT_VIA_CAPABILITY WH1TEEND_ROM_BOOTSEL_VIA_CAPABILITY
#endif

#ifdef WH1TEEND_BOOT_VIA_CAPABILITY
#    include <string.h>
#    include "bootloader.h"
#    include "deferred_exec.h"

static uint32_t reboot_to_bootloader(uint32_t trigger_time, void *cb_arg) {
    (void)trigger_time;
    (void)cb_arg;
    bootloader_jump();
    return 0;
}

static void boot_via_custom_value(uint8_t *data) {
    if (data[0] == WH1TEEND_VIA_GET_CUSTOM) {
        static const uint8_t capability[] = WH1TEEND_BOOT_VIA_CAPABILITY;
        memcpy(data + 3, capability, sizeof capability);
    } else if (data[0] != WH1TEEND_VIA_SET_CUSTOM || data[3] != WH1TEEND_BKBOOT_VIA_ENTER || defer_exec(WH1TEEND_BKBOOT_VIA_DELAY_MS, reboot_to_bootloader, NULL) == INVALID_DEFERRED_TOKEN) {
        // The delay lets VIA send the reply before USB disconnects.
        data[0] = WH1TEEND_VIA_UNHANDLED;
    }
}
#endif

#ifdef COMMUNITY_MODULE_SPLIT_CLONE_ENABLE
#    include "keyboard.h"
#    include "split_clone/split_clone.h"

// GET reports the sender state (page in the first value byte); SET with 1
// restarts it on the USB half.
static void split_clone_via_custom_value(uint8_t *data) {
    if (data[0] == WH1TEEND_VIA_GET_CUSTOM) {
        split_clone_tx_report(data[3], data + 3);
    } else if (data[0] == WH1TEEND_VIA_SET_CUSTOM && data[3] == 1 && is_keyboard_master()) {
        split_clone_tx_restart();
    } else {
        data[0] = WH1TEEND_VIA_UNHANDLED;
    }
}
#endif

_Static_assert(RAW_EPSIZE == WH1TEEND_REPORT_SIZE, "Custom values require a full raw HID report");
_Static_assert(id_custom_channel == WH1TEEND_VIA_CUSTOM_CHANNEL && id_custom_get_value == WH1TEEND_VIA_GET_CUSTOM && id_custom_set_value == WH1TEEND_VIA_SET_CUSTOM && id_unhandled == WH1TEEND_VIA_UNHANDLED, "QMK VIA custom header changed");

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (length == 0) {
        return;
    }
    if (length == WH1TEEND_REPORT_SIZE && data[1] == WH1TEEND_VIA_CUSTOM_CHANNEL) {
#ifdef WH1TEEND_BOOT_VIA_CAPABILITY
        if (data[2] == WH1TEEND_BKBOOT_VIA_VALUE) {
            boot_via_custom_value(data);
            return;
        }
#endif
#ifdef COMMUNITY_MODULE_SPLIT_CLONE_ENABLE
        if (data[2] == WH1TEEND_SPLIT_CLONE_VIA_VALUE) {
            split_clone_via_custom_value(data);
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
    data[0] = WH1TEEND_VIA_UNHANDLED;
}
