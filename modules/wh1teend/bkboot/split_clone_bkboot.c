// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later

// split_clone image adapter for bkboot apps (split_clone.h). What travels is the
// installed signed package, header then image, exactly as bkboot stored it. Only
// a newer version is sent, and the other half reboots into bkboot, which checks
// signature, board and rollback floor before installing, as for a USB update.
// Nothing here can install firmware bkboot would reject.

#ifdef COMMUNITY_MODULE_SPLIT_CLONE_ENABLE

#    include <string.h>
#    include QMK_KEYBOARD_H
#    include "bootloader.h"
#    include "hardware/regs/addressmap.h"
#    include "hardware/structs/watchdog.h"
#    include "../split_clone/split_clone.h"
#    include "../common/protocol_generated.h"

#    define HEADER WH1TEEND_BKFW_HEADER_BYTES

// bkboot looks for the staged package where split_clone writes it.
_Static_assert(SPLIT_CLONE_STAGING_OFFSET == WH1TEEND_BKBOOT_STAGING_OFFSET && SPLIT_CLONE_STAGING_BYTES == WH1TEEND_BKBOOT_STAGING_BYTES, "split_clone staging differs from bkboot's");
_Static_assert(SPLIT_CLONE_PAGE_BYTES == WH1TEEND_BKBOOT_PAGE_BYTES && SPLIT_CLONE_SECTOR_BYTES == WH1TEEND_BKBOOT_SECTOR_BYTES, "flash geometry differs from bkboot's");
_Static_assert(WH1TEEND_BKBOOT_FLASH_BASE == XIP_BASE, "split_clone addresses flash from XIP_BASE");
_Static_assert(HEADER + WH1TEEND_BKBOOT_MAX_IMAGE <= WH1TEEND_BKBOOT_STAGING_BYTES, "a whole package fits in staging");

static uint32_t get_u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static const uint8_t *header(void) {
    return clone_flash() + WH1TEEND_BKBOOT_HEADER_OFFSET;
}

// Size of the installed package (header + image), or 0 without a bkboot header.
uint32_t clone_image_size(void) {
    if (memcmp(header(), WH1TEEND_BKFW_MAGIC, 4)) return 0;
    const uint32_t size = get_u32(header() + WH1TEEND_BKFW_IMAGE_SIZE_OFFSET);
    return size && size <= WH1TEEND_BKBOOT_MAX_IMAGE ? HEADER + size : 0;
}

// The package as a .bkfw: the stored header, then the image.
void clone_image_read(uint8_t *dst, uint32_t off, uint32_t len) {
    if (off < HEADER) {
        const uint32_t n = len < HEADER - off ? len : HEADER - off;
        memcpy(dst, header() + off, n);
        dst += n, off += n, len -= n;
    }
    memcpy(dst, clone_flash() + WH1TEEND_BKBOOT_APP_OFFSET + (off - HEADER), len);
}

// The signed version of the installed package, 0 without one.
uint32_t clone_image_id(void) {
    return clone_image_size() ? get_u32(header() + WH1TEEND_BKFW_VERSION_OFFSET) : 0;
}

// bkboot refuses anything below its rollback floor, so only a newer version goes.
bool clone_image_wanted(uint32_t own_version, uint32_t other_version) {
    return own_version > other_version;
}

// bkboot verifies the rest after the reboot.
bool clone_image_valid(const uint8_t *package, uint32_t size) {
    return size > HEADER && !memcmp(package, WH1TEEND_BKFW_MAGIC, 4);
}

// Reboot into bkboot with the staged package flagged for installation.
void clone_install(uint32_t size) {
    (void)size;
    watchdog_hw->scratch[0] = WH1TEEND_BKBOOT_STAGED_MAGIC;
    mcu_reset();
}

#endif
