// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "common/protocol_generated.h"

// Called only for a full channel-0 report. False leaves the request unchanged.
bool layer_meta_via_custom_value(uint8_t *data);
bool text_slots_via_custom_value(uint8_t *data);
bool tap_hold_via_custom_value(uint8_t *data);
bool os_profile_via_custom_value(uint8_t *data);
// users/ec11/split_clone.c, split clone builds only.
bool split_clone_via_custom_value(uint8_t *data);

static inline uint16_t wh1teend_get_le16(const uint8_t *p) {
    return p[0] | ((uint16_t)p[1] << 8);
}

static inline void wh1teend_put_le16(uint8_t *p, uint16_t value) {
    p[0] = value;
    p[1] = value >> 8;
}
