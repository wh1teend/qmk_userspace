// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// bkboot owns the boot path: a double-tapped reset must not enter the ROM bootloader.
#undef RP2040_BOOTLOADER_DOUBLE_TAP_RESET
#undef RP2040_BOOTLOADER_DOUBLE_TAP_RESET_LED
#undef RP2040_BOOTLOADER_DOUBLE_TAP_RESET_TIMEOUT
