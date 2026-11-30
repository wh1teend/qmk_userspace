// SPDX-License-Identifier: GPL-2.0-or-later
#include "bootloader.h"
#include "hardware/structs/watchdog.h"
#include "hardware/watchdog.h"
#include "../common/protocol_generated.h"

void mcu_reset(void) {
    watchdog_reboot(0, 0, 0);
    for (;;) {
        tight_loop_contents();
    }
}

#ifdef BKBOOT_ROM_ESCAPE
// Owner-signed escape app (BKBOOT_ROM_ESCAPE=yes): installed through bkboot, but its boot requests
// enter the RP2040 ROM bootloader, so a board without a reachable BOOT button can go back to
// unsigned firmware. Do not ship it as a regular update.
#    include "pico/bootrom.h"

void bootloader_jump(void) {
    reset_usb_boot(0, 0);
}
#else
void bootloader_jump(void) {
    watchdog_hw->scratch[0] = WH1TEEND_BKBOOT_SCRATCH_MAGIC;
    mcu_reset();
}
#endif
