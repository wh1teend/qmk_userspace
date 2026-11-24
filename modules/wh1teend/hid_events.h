// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define WH1TEEND_EVENT_BYTES 32

bool layer_meta_next_event(uint8_t report[WH1TEEND_EVENT_BYTES]);
bool text_slots_next_event(uint8_t report[WH1TEEND_EVENT_BYTES]);
