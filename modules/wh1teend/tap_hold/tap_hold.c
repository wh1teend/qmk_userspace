// SPDX-License-Identifier: GPL-2.0-or-later
#include <string.h>

#include "action.h"
#include "action_tapping.h"
#include "community_modules.h"
#include "eeconfig.h"
#include "keycodes.h"
#include "../via_custom_values.h"

#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
#    include "argos.h"
extern argos_config_t argos_config;
uint16_t argos_get_tapping_term(uint16_t keycode, keyrecord_t *record);
uint16_t argos_get_quick_tap_term(uint16_t keycode, keyrecord_t *record);
uint16_t argos_get_flow_tap_term(uint16_t keycode, keyrecord_t *record, uint16_t prev_keycode);
#endif

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 0, 0);

enum { BASE = WH1TEEND_LAYER_META_BYTES };

typedef struct {
    uint8_t version;
    uint8_t flags;
    uint8_t tap[2];
    uint8_t quick[2];
    uint8_t flow[2];
} tap_global_t;

typedef struct {
    uint8_t flags;
    uint8_t term[2];
} tap_key_t;

static tap_global_t settings;
static tap_key_t keys[MATRIX_ROWS][MATRIX_COLS];

_Static_assert(sizeof(settings) == WH1TEEND_TAP_HOLD_GLOBAL_SIZE && sizeof(tap_key_t) == WH1TEEND_TAP_HOLD_KEY_SIZE, "Tap-hold wire and storage layout changed");
_Static_assert(sizeof(settings) + sizeof(keys) == WH1TEEND_TAP_HOLD_BYTES && BASE + WH1TEEND_TAP_HOLD_BYTES <= EECONFIG_KB_DATA_SIZE, "Tap-hold exceeds keyboard EEPROM");
_Static_assert(MATRIX_ROWS <= UINT8_MAX && MATRIX_COLS <= UINT8_MAX, "Tap-hold rows and columns must fit in a report");
#ifdef SPLIT_KEYBOARD
_Static_assert(MATRIX_ROWS % 2 == 0, "Split handedness requires two equal row groups");
#endif

static bool valid_key_flags(uint8_t flags) {
    return flags <= WH1TEEND_TAP_HOLD_KEY_MASK &&
           ((flags >> WH1TEEND_TAP_HOLD_OVERRIDE_PERMISSIVE_SHIFT) & WH1TEEND_TAP_HOLD_OVERRIDE_MASK) != WH1TEEND_TAP_HOLD_OVERRIDE_MASK &&
           ((flags >> WH1TEEND_TAP_HOLD_OVERRIDE_HOLD_OTHER_SHIFT) & WH1TEEND_TAP_HOLD_OVERRIDE_MASK) != WH1TEEND_TAP_HOLD_OVERRIDE_MASK &&
           ((flags >> WH1TEEND_TAP_HOLD_OVERRIDE_CHORDAL_SHIFT) & WH1TEEND_TAP_HOLD_OVERRIDE_MASK) != WH1TEEND_TAP_HOLD_OVERRIDE_MASK;
}

static bool valid_position(keypos_t key) {
    return key.row < MATRIX_ROWS && key.col < MATRIX_COLS;
}

static const tap_key_t *key_override(const keyrecord_t *record) {
    return record->event.type == KEY_EVENT && valid_position(record->event.key) ? &keys[record->event.key.row][record->event.key.col] : NULL;
}

static uint8_t default_flags(void) {
#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
    uint8_t flags = argos_config.flow_tap_term != 0 ? WH1TEEND_TAP_HOLD_FLOW : 0;
#else
    uint8_t flags = FLOW_TAP_TERM != 0 ? WH1TEEND_TAP_HOLD_FLOW : 0;
#endif
#ifdef PERMISSIVE_HOLD
    flags |= WH1TEEND_TAP_HOLD_PERMISSIVE;
#endif
#ifdef HOLD_ON_OTHER_KEY_PRESS
    flags |= WH1TEEND_TAP_HOLD_HOLD_OTHER;
#endif
    return flags;
}

static bool enabled_for_key(const keyrecord_t *record, uint8_t shift, uint8_t global_flag) {
    const tap_key_t *key = key_override(record);
    uint8_t override = key == NULL ? WH1TEEND_TAP_HOLD_OVERRIDE_INHERIT : (key->flags >> shift) & WH1TEEND_TAP_HOLD_OVERRIDE_MASK;
    uint8_t flags = settings.version == WH1TEEND_TAP_HOLD_VERSION ? settings.flags : default_flags();
    return override == WH1TEEND_TAP_HOLD_OVERRIDE_INHERIT ? (flags & global_flag) != 0 : override == WH1TEEND_TAP_HOLD_OVERRIDE_ON;
}

void keyboard_post_init_tap_hold(void) {
    eeconfig_read_kb_datablock(&settings, BASE, sizeof(settings));
    if (settings.version != WH1TEEND_TAP_HOLD_VERSION || settings.flags > WH1TEEND_TAP_HOLD_GLOBAL_MASK) {
        memset(&settings, 0, sizeof(settings));
    }
    eeconfig_read_kb_datablock(keys, BASE + sizeof(settings), sizeof(keys));
    for (unsigned row = 0; row < MATRIX_ROWS; ++row) {
        for (unsigned col = 0; col < MATRIX_COLS; ++col) {
            if (!valid_key_flags(keys[row][col].flags)) {
                keys[row][col] = (tap_key_t){0};
            }
        }
    }
}

uint16_t get_tapping_term(uint16_t keycode, keyrecord_t *record) {
#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
    if (IS_QK_TAP_DANCE(keycode)) {
        return argos_get_tapping_term(keycode, record);
    }
#endif
    const tap_key_t *key = key_override(record);
    uint16_t term = key == NULL ? 0 : wh1teend_get_le16(key->term);
    if (term == 0) {
        term = wh1teend_get_le16(settings.tap);
    }
    if (term != 0) {
        return term;
    }
#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
    if (argos_config.global_tapping_term != 0) {
        return argos_config.global_tapping_term;
    }
    return argos_get_tapping_term(keycode, record);
#else
    return TAPPING_TERM;
#endif
}

uint16_t get_quick_tap_term(uint16_t keycode, keyrecord_t *record) {
    if (settings.version == WH1TEEND_TAP_HOLD_VERSION && !IS_QK_TAP_DANCE(keycode)) {
        return wh1teend_get_le16(settings.quick);
    }
#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
    return argos_get_quick_tap_term(keycode, record);
#else
    return QUICK_TAP_TERM;
#endif
}

uint16_t get_flow_tap_term(uint16_t keycode, keyrecord_t *record, uint16_t prev_keycode) {
    if (settings.version == WH1TEEND_TAP_HOLD_VERSION && !IS_QK_TAP_DANCE(keycode)) {
        return (settings.flags & WH1TEEND_TAP_HOLD_FLOW) && is_flow_tap_key(keycode) && is_flow_tap_key(prev_keycode) ? wh1teend_get_le16(settings.flow) : 0;
    }
#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
    return argos_get_flow_tap_term(keycode, record, prev_keycode);
#else
    return is_flow_tap_key(keycode) && is_flow_tap_key(prev_keycode) ? FLOW_TAP_TERM : 0;
#endif
}

bool get_permissive_hold(uint16_t keycode, keyrecord_t *record) {
    return enabled_for_key(record, WH1TEEND_TAP_HOLD_OVERRIDE_PERMISSIVE_SHIFT, WH1TEEND_TAP_HOLD_PERMISSIVE);
}

bool get_hold_on_other_key_press(uint16_t keycode, keyrecord_t *record) {
    return enabled_for_key(record, WH1TEEND_TAP_HOLD_OVERRIDE_HOLD_OTHER_SHIFT, WH1TEEND_TAP_HOLD_HOLD_OTHER);
}

char chordal_hold_handedness(keypos_t key) {
#ifdef SPLIT_KEYBOARD
    if (valid_position(key)) {
        return key.row < MATRIX_ROWS / 2 ? 'L' : 'R';
    }
#endif
    return '*';
}

// QMK's unused weak handedness implementation refers to this symbol.
const char chordal_hold_layout[MATRIX_ROWS][MATRIX_COLS] PROGMEM;

bool get_chordal_hold(uint16_t tap_keycode, keyrecord_t *tap_record, uint16_t other_keycode, keyrecord_t *other_record) {
    return !enabled_for_key(tap_record, WH1TEEND_TAP_HOLD_OVERRIDE_CHORDAL_SHIFT, WH1TEEND_TAP_HOLD_CHORDAL) || get_chordal_hold_default(tap_record, other_record);
}

bool tap_hold_via_custom_value(uint8_t *data) {
    bool get = data[0] == WH1TEEND_VIA_GET_CUSTOM;
    bool set = data[0] == WH1TEEND_VIA_SET_CUSTOM;
    switch (data[2]) {
        case WH1TEEND_VIA_TAP_HOLD_INFO:
            if (get) {
                data[3] = WH1TEEND_TAP_HOLD_VERSION;
                data[4] = MATRIX_ROWS;
                data[5] = MATRIX_COLS;
                data[6] = WH1TEEND_TAP_HOLD_FEATURE_MASK;
                return true;
            }
            break;
        case WH1TEEND_VIA_TAP_HOLD_GLOBAL:
            if (get) {
                tap_global_t current = settings;
                if (settings.version != WH1TEEND_TAP_HOLD_VERSION) {
                    current.version = WH1TEEND_TAP_HOLD_VERSION;
                    current.flags = default_flags();
#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
                    wh1teend_put_le16(current.quick, argos_config.quick_tap_term);
                    wh1teend_put_le16(current.flow, argos_config.flow_tap_term);
#else
                    wh1teend_put_le16(current.quick, QUICK_TAP_TERM);
                    wh1teend_put_le16(current.flow, FLOW_TAP_TERM);
#endif
                }
                memcpy(data + 3, &current, sizeof(current));
                return true;
            }
            if (set && data[3] == WH1TEEND_TAP_HOLD_VERSION && data[4] <= WH1TEEND_TAP_HOLD_GLOBAL_MASK) {
                memcpy(&settings, data + 3, sizeof(settings));
                eeconfig_update_kb_datablock(&settings, BASE, sizeof(settings));
                return true;
            }
            break;
        case WH1TEEND_VIA_TAP_HOLD_KEY: {
            uint8_t row = data[3], col = data[4];
            if (row >= MATRIX_ROWS || col >= MATRIX_COLS) {
                break;
            }
            tap_key_t *key = &keys[row][col];
            if (get) {
                memcpy(data + 5, key, sizeof(*key));
                return true;
            }
            if (set && valid_key_flags(data[5])) {
                memcpy(key, data + 5, sizeof(*key));
                eeconfig_update_kb_datablock(key, BASE + sizeof(settings) + ((uint32_t)row * MATRIX_COLS + col) * sizeof(*key), sizeof(*key));
                return true;
            }
            break;
        }
        case WH1TEEND_VIA_TAP_HOLD_RESET:
            if (set) {
                memset(keys, 0, sizeof(keys));
                eeconfig_update_kb_datablock(keys, BASE + sizeof(settings), sizeof(keys));
                return true;
            }
            break;
    }
    return false;
}
