// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Called only for a full channel-0 report. False leaves the request unchanged.
bool layer_meta_via_custom_value(uint8_t *data);
bool text_slots_via_custom_value(uint8_t *data);
