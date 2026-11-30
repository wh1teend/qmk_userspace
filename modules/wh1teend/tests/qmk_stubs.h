// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "keycodes.h"

#define MATRIX_ROWS 8
#define MATRIX_COLS 6
#define DYNAMIC_KEYMAP_LAYER_COUNT 32
#define RAW_EPSIZE 32
#define COMMUNITY_MODULE_LAYER_META_ENABLE
#define COMMUNITY_MODULE_TAP_HOLD_ENABLE
#define COMMUNITY_MODULE_OS_PROFILE_ENABLE
#define SPLIT_KEYBOARD
#define MAGIC_ENABLE
#define PROGMEM
#define TAPPING_TERM 200
#define QUICK_TAP_TERM 175
#define ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(a, b, c) _Static_assert(a == 1, "Wrong module API")
// quantum_keycodes.h, reached through quantum.h on the keyboard.
#define QK_LCTL 0x0100
#define QK_LSFT 0x0200
#define QK_LGUI 0x0800

#include "../tap_hold/post_config.h"

#define COMMUNITY_MODULE_ARGOS_ENABLE
typedef struct {
    uint16_t global_tapping_term, quick_tap_term, flow_tap_term;
} argos_config_t;

enum { id_custom_set_value = 7, id_custom_get_value = 8, id_custom_channel = 0, id_unhandled = 255 };
enum { KEY_EVENT = 1, ENCODER_CW_EVENT = 2, COMBO_EVENT = 4 };
typedef struct {
    uint8_t row, col;
} keypos_t;
typedef struct {
    struct {
        keypos_t key;
        uint8_t  type;
        bool     pressed;
    } event;
} keyrecord_t;
typedef uint32_t layer_state_t;
typedef enum { OS_UNSURE, OS_LINUX, OS_WINDOWS, OS_MACOS, OS_IOS } os_variant_t;
typedef struct {
    bool swap_lctl_lgui, swap_rctl_rgui, oneshot_enable;
} keymap_config_t;
extern keymap_config_t keymap_config;
extern layer_state_t   default_layer_state;

uint32_t     eeconfig_read_kb_datablock(void *dst, uint32_t off, uint32_t len);
uint32_t     eeconfig_update_kb_datablock(const void *src, uint32_t off, uint32_t len);
void         eeconfig_read_keymap(keymap_config_t *dest);
void         default_layer_set(layer_state_t state);
bool         is_keyboard_master(void);
os_variant_t detected_host_os(void);
bool         is_flow_tap_key(uint16_t keycode);
bool         get_chordal_hold_default(keyrecord_t *tap, keyrecord_t *other);
char         chordal_hold_handedness(keypos_t key);
uint16_t     get_tapping_term(uint16_t keycode, keyrecord_t *record);
uint16_t     get_quick_tap_term(uint16_t keycode, keyrecord_t *record);
uint16_t     get_flow_tap_term(uint16_t keycode, keyrecord_t *record, uint16_t prev_keycode);
bool         get_chordal_hold(uint16_t tap_hold_keycode, keyrecord_t *tap_record, uint16_t other_keycode, keyrecord_t *other_record);
bool         get_permissive_hold(uint16_t keycode, keyrecord_t *record);
bool         get_hold_on_other_key_press(uint16_t keycode, keyrecord_t *record);
bool         process_detected_host_os_os_profile(os_variant_t os);
void         keyboard_post_init_tap_hold(void);
void         keyboard_post_init_os_profile(void);
void         via_custom_value_command_kb(uint8_t *data, uint8_t length);
void         __wrap_eeconfig_update_keymap(const keymap_config_t *config);
bool         __wrap_process_magic(uint16_t keycode, keyrecord_t *record);
bool         process_record_os_profile(uint16_t keycode, keyrecord_t *record);
void         register_code16(uint16_t code);
void         unregister_code16(uint16_t code);
