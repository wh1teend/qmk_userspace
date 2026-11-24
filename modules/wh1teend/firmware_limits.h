// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#define WH1TEEND_LAYER_NAME_MAX 24

#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
#    if !defined(ARGOS_EEPROM_SIZE_CALC) || !defined(ARGOS_RGB_MATRIX_ENTRIES) || !defined(ARGOS_TAP_DANCE_ENTRIES) || !defined(DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE)
#        error "The wh1teend modules must come after Argos in keymap.json"
#    endif
#    undef DYNAMIC_KEYMAP_LAYER_COUNT
#    define DYNAMIC_KEYMAP_LAYER_COUNT 32
#    undef ARGOS_RGB_MATRIX_ENTRIES
#    define ARGOS_RGB_MATRIX_ENTRIES (RGBLIGHT_LED_COUNT * DYNAMIC_KEYMAP_LAYER_COUNT)
// Argos reports the count in one byte and uses an 8-bit allocation loop counter.
#    undef ARGOS_TAP_DANCE_ENTRIES
#    define ARGOS_TAP_DANCE_ENTRIES 255
#    undef DYNAMIC_KEYMAP_MACRO_COUNT
#    define DYNAMIC_KEYMAP_MACRO_COUNT 128
#    undef DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE
#    define DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE (16 * 1024)

// Preprocessor-only sizes for eeconfig.h. The actual QMK layout is checked in text_slots.c.
#    define WH1TEEND_EEPROM_HEADROOM 2048
#    define WH1TEEND_QMK_CORE_SIZE 37
#    define WH1TEEND_VIA_CONFIG_SIZE 4
#    ifdef ENCODER_MAP_ENABLE
#        define WH1TEEND_EC11_ENCODER_BYTES (DYNAMIC_KEYMAP_LAYER_COUNT * 2 * 4)
#    else
#        define WH1TEEND_EC11_ENCODER_BYTES 0
#    endif
#    define WH1TEEND_VIA_MAP_BYTES (DYNAMIC_KEYMAP_LAYER_COUNT * MATRIX_ROWS * MATRIX_COLS * 2 + WH1TEEND_EC11_ENCODER_BYTES)
#endif

#ifndef DYNAMIC_KEYMAP_LAYER_COUNT
#    define DYNAMIC_KEYMAP_LAYER_COUNT 4
#endif

#ifdef COMMUNITY_MODULE_LAYER_META_ENABLE
#    define WH1TEEND_LAYER_META_BYTES (4 + DYNAMIC_KEYMAP_LAYER_COUNT * (1 + WH1TEEND_LAYER_NAME_MAX))
#else
#    define WH1TEEND_LAYER_META_BYTES 0
#endif
#ifdef COMMUNITY_MODULE_TAP_HOLD_ENABLE
#    define WH1TEEND_TAP_HOLD_BYTES (8 + MATRIX_ROWS * MATRIX_COLS * 3)
#else
#    define WH1TEEND_TAP_HOLD_BYTES 0
#endif
#ifdef COMMUNITY_MODULE_OS_PROFILE_ENABLE
#    define WH1TEEND_OS_PROFILE_BYTES (1 + 5 * 3)
#else
#    define WH1TEEND_OS_PROFILE_BYTES 0
#endif

#define WH1TEEND_KB_DATA_BYTES (WH1TEEND_LAYER_META_BYTES + WH1TEEND_TAP_HOLD_BYTES + WH1TEEND_OS_PROFILE_BYTES)
#if WH1TEEND_KB_DATA_BYTES > 0
#    ifdef EECONFIG_KB_DATA_SIZE
#        error "The wh1teend modules require exclusive use of the keyboard datablock"
#    endif
#    define EECONFIG_KB_DATA_SIZE WH1TEEND_KB_DATA_BYTES
#endif
