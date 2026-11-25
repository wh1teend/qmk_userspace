// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "common/protocol_generated.h"

bool layer_meta_next_event(uint8_t report[WH1TEEND_REPORT_SIZE]);
bool text_slots_next_event(uint8_t report[WH1TEEND_REPORT_SIZE]);
