// SPDX-License-Identifier: GPL-2.0-or-later
#include "bootloader.h"
#include "hardware/structs/watchdog.h"
#include "hardware/watchdog.h"

void mcu_reset(void) {
    watchdog_reboot(0, 0, 0);
    for (;;) {
        tight_loop_contents();
    }
}

void bootloader_jump(void) {
    watchdog_hw->scratch[0] = 0x424B4254u;
    mcu_reset();
}
