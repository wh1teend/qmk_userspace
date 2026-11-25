// SPDX-License-Identifier: GPL-2.0-or-later
#include "bootloader.h"
#include "hardware/structs/watchdog.h"
#include "hardware/watchdog.h"
#include "../../modules/wh1teend/common/protocol_generated.h"

void mcu_reset(void) {
    watchdog_reboot(0, 0, 0);
    for (;;) {
        tight_loop_contents();
    }
}

void bootloader_jump(void) {
    watchdog_hw->scratch[0] = WH1TEEND_BKBOOT_SCRATCH_MAGIC;
    mcu_reset();
}
