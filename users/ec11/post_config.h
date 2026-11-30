// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#undef RP2040_BOOTLOADER_DOUBLE_TAP_RESET
#undef RP2040_BOOTLOADER_DOUBLE_TAP_RESET_LED
#undef RP2040_BOOTLOADER_DOUBLE_TAP_RESET_TIMEOUT

// Force-included before any source, so QMK's transaction enum gets fixed numbers.
#include "split_transaction_ids.h"
