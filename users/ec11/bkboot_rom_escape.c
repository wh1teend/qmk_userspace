// SPDX-License-Identifier: GPL-2.0-or-later
// Owner-signed escape app (BKBOOT_ROM_ESCAPE=yes): installed through bkboot, but its boot requests
// enter the RP2040 ROM bootloader, so a board without a reachable BOOT button can go back to
// unsigned firmware. Do not ship it as a regular update.
#include "bootloader.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"

void mcu_reset(void) {
    watchdog_reboot(0, 0, 0);
    for (;;) {
        tight_loop_contents();
    }
}

void bootloader_jump(void) {
    reset_usb_boot(0, 0);
}
