// SPDX-License-Identifier: GPL-2.0-or-later
#include "qmk_stubs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

keymap_config_t keymap_config;
layer_state_t default_layer_state = 8;
argos_config_t argos_config = {213, 177, 123};
static uint8_t nv[EECONFIG_KB_DATA_SIZE];
static keymap_config_t persisted;
static os_variant_t detected;
static bool master = true;
static unsigned writes;

uint32_t eeconfig_read_kb_datablock(void *dst, uint32_t off, uint32_t len) {
    assert(off + len <= sizeof(nv));
    memcpy(dst, nv + off, len);
    return len;
}

uint32_t eeconfig_update_kb_datablock(const void *src, uint32_t off, uint32_t len) {
    assert(off >= WH1TEEND_LAYER_META_BYTES && off + len <= sizeof(nv));
    memcpy(nv + off, src, len);
    ++writes;
    return len;
}

void eeconfig_read_keymap(keymap_config_t *dest) { *dest = persisted; }
void __real_eeconfig_update_keymap(const keymap_config_t *config) { persisted = *config; }
void default_layer_set(layer_state_t state) { default_layer_state = state; }
bool is_keyboard_master(void) { return master; }
os_variant_t detected_host_os(void) { return detected; }

bool __real_process_magic(uint16_t keycode, keyrecord_t *record) {
    (void)record;
    if (keycode != 123) {
        return true;
    }
    eeconfig_read_keymap(&keymap_config);
    keymap_config.swap_lctl_lgui = !keymap_config.swap_lctl_lgui;
    __wrap_eeconfig_update_keymap(&keymap_config);
    return false;
}

bool is_flow_tap_key(uint16_t keycode) { return keycode == 4; }
uint16_t argos_get_tapping_term(uint16_t code, keyrecord_t *record) {
    (void)record;
    return IS_QK_TAP_DANCE(code) ? 321 : TAPPING_TERM;
}
uint16_t argos_get_quick_tap_term(uint16_t code, keyrecord_t *record) {
    (void)code;
    (void)record;
    return argos_config.quick_tap_term;
}
uint16_t argos_get_flow_tap_term(uint16_t code, keyrecord_t *record, uint16_t prev) {
    (void)record;
    return is_flow_tap_key(code) && is_flow_tap_key(prev) ? argos_config.flow_tap_term : 0;
}

bool get_chordal_hold_default(keyrecord_t *tap, keyrecord_t *other) {
    if (tap->event.type != KEY_EVENT || other->event.type != KEY_EVENT) {
        return true;
    }
    char a = chordal_hold_handedness(tap->event.key), b = chordal_hold_handedness(other->event.key);
    return a == '*' || b == '*' || a != b;
}

bool layer_meta_via_custom_value(uint8_t *data) {
    (void)data;
    return false;
}

#define REQUEST(...) ((const uint8_t[32]){__VA_ARGS__})
static void check(const uint8_t req[32], const uint8_t reply[32]) {
    uint8_t data[32];
    memcpy(data, req, sizeof(data));
    via_custom_value_command_kb(data, sizeof(data));
    assert(memcmp(data, reply, sizeof(data)) == 0);
}
#define ECHO(...) check(REQUEST(__VA_ARGS__), REQUEST(__VA_ARGS__))
#define REJECT(command, ...) check(REQUEST(command, 0, __VA_ARGS__), REQUEST(255, 0, __VA_ARGS__))

static void test_tap_hold(void) {
    keyrecord_t left = {.event = {{3, 5}, KEY_EVENT}}, right = {.event = {{4, 0}, KEY_EVENT}};
    keyrecord_t same = {.event = {{0, 0}, KEY_EVENT}}, combo = {.event = {{3, 5}, COMBO_EVENT}};
    keyrecord_t encoder = {.event = {{3, 5}, ENCODER_CW_EVENT}}, invalid = {.event = {{8, 0}, KEY_EVENT}};
    keyboard_post_init_tap_hold();
    check(REQUEST(8, 0, 0x78), REQUEST(8, 0, 0x78, 1, 8, 6, 0x3f));
    check(REQUEST(8, 0, 0x79), REQUEST(8, 0, 0x79, 1, 8, 0, 0, 177, 0, 123, 0));
    assert(get_tapping_term(4, &left) == 213);
    assert(get_quick_tap_term(4, &left) == 177);
    assert(get_flow_tap_term(4, &left, 4) == 123);
    assert(get_flow_tap_term(4, &left, 5) == 0);
    assert(get_chordal_hold(4, &left, 4, &same));
    assert(!get_permissive_hold(4, &left) && !get_hold_on_other_key_press(4, &left));
    assert(chordal_hold_handedness(left.event.key) == 'L' && chordal_hold_handedness(right.event.key) == 'R');
    assert(chordal_hold_handedness(invalid.event.key) == '*');
    REJECT(7, 0x78);
    REJECT(7, 0x79, 2, 1);
    REJECT(7, 0x79, 1, 16);
    REJECT(8, 0x7a, 8, 0);
    REJECT(7, 0x7a, 7, 6);
    REJECT(7, 0x7a, 3, 5, 3);
    REJECT(7, 0x7a, 3, 5, 12);
    REJECT(7, 0x7a, 3, 5, 48);
    REJECT(7, 0x7a, 3, 5, 64);
    REJECT(8, 0x7b);
    assert(writes == 0);
    ECHO(7, 0, 0x79, 1, 15, 16, 1, 44, 1, 90, 0);
    ECHO(7, 0, 0x7a, 3, 5, 0x2a, 9, 2);  // All three overrides off.
    ECHO(7, 0, 0x7a, 0, 0, 0x15, 17, 0);  // All three overrides on.
    assert(writes == 3);
    check(REQUEST(8, 0, 0x79), REQUEST(8, 0, 0x79, 1, 15, 16, 1, 44, 1, 90, 0));
    check(REQUEST(8, 0, 0x7a, 3, 5), REQUEST(8, 0, 0x7a, 3, 5, 0x2a, 9, 2));
    keyboard_post_init_tap_hold();
    assert(get_tapping_term(4, &left) == 521);
    assert(get_tapping_term(4, &combo) == 272 && get_tapping_term(4, &encoder) == 272 && get_tapping_term(4, &invalid) == 272);
    assert(get_tapping_term(0x57fe, &left) == 321 && get_quick_tap_term(0x57fe, &left) == 177);
    assert(get_quick_tap_term(4, &left) == 300 && get_flow_tap_term(4, &left, 4) == 90);
    assert(get_chordal_hold(4, &left, 4, &same));
    assert(!get_chordal_hold(4, &same, 4, &left));
    assert(get_chordal_hold(4, &same, 4, &right) && get_chordal_hold(4, &same, 4, &combo));
    assert(!get_permissive_hold(4, &left) && !get_hold_on_other_key_press(4, &left));
    assert(get_permissive_hold(4, &combo) && get_hold_on_other_key_press(4, &encoder));
    ECHO(7, 0, 0x79, 1, 0, 0, 0, 0, 0, 90, 0);
    assert(get_tapping_term(4, &right) == 213);
    assert(get_quick_tap_term(4, &right) == 0 && get_flow_tap_term(4, &right, 4) == 0);
    assert(get_permissive_hold(4, &same) && get_hold_on_other_key_press(4, &same));
    assert(!get_permissive_hold(4, &right) && !get_hold_on_other_key_press(4, &right));
    ECHO(7, 0, 0x7b);
    keyboard_post_init_tap_hold();
    ECHO(8, 0, 0x7a, 3, 5);
    ECHO(8, 0, 0x7a, 0, 0);
    assert(get_tapping_term(4, &left) == 213 && !get_permissive_hold(4, &same));
    assert(!get_hold_on_other_key_press(4, &same));
    assert(writes == 5);
}

static void test_os_profile(void) {
    unsigned before = writes;
    keyboard_post_init_os_profile();
    assert(writes == before + 1);
    check(REQUEST(8, 0, 0x7c), REQUEST(8, 0, 0x7c, 1, 0, 0));
    check(REQUEST(8, 0, 0x7d, 4), REQUEST(8, 0, 0x7d, 4, 0, 0, 255));
    REJECT(7, 0x7c);
    REJECT(8, 0x7d, 5);
    REJECT(7, 0x7d, 3, 2, 0, 255);
    REJECT(7, 0x7d, 3, 1, 2, 255);
    REJECT(7, 0x7d, 3, 1, 0, 32);
    REJECT(8, 0x7e);
    ECHO(7, 0, 0x7d, 3, 1, 1, 31);
    ECHO(7, 0, 0x7d, 4, 1, 0, 255);
    keyboard_post_init_os_profile();
    check(REQUEST(8, 0, 0x7d, 3), REQUEST(8, 0, 0x7d, 3, 1, 1, 31));
    assert(default_layer_state == 8 && !keymap_config.swap_lctl_lgui && !keymap_config.swap_rctl_rgui);
    master = false;
    detected = OS_MACOS;
    assert(process_detected_host_os_os_profile(detected));
    REJECT(7, 0x7e);
    check(REQUEST(8, 0, 0x7c), REQUEST(8, 0, 0x7c, 1, 0, 0));
    assert(default_layer_state == 8 && !keymap_config.swap_lctl_lgui && !keymap_config.swap_rctl_rgui);
    master = true;
    assert(process_detected_host_os_os_profile(detected));
    check(REQUEST(8, 0, 0x7c), REQUEST(8, 0, 0x7c, 1, 3, 1));
    assert(default_layer_state == 0x80000000u && keymap_config.swap_lctl_lgui && keymap_config.swap_rctl_rgui);
    assert(!persisted.swap_lctl_lgui && !persisted.swap_rctl_rgui);
    keymap_config.oneshot_enable = true;
    __wrap_eeconfig_update_keymap(&keymap_config);
    assert(!persisted.swap_lctl_lgui && !persisted.swap_rctl_rgui && persisted.oneshot_enable);
    assert(!__wrap_process_magic(123, &(keyrecord_t){0}));
    assert(persisted.swap_lctl_lgui && !persisted.swap_rctl_rgui && keymap_config.swap_lctl_lgui && keymap_config.swap_rctl_rgui);
    detected = OS_IOS;
    ECHO(7, 0, 0x7e);
    check(REQUEST(8, 0, 0x7c), REQUEST(8, 0, 0x7c, 1, 4, 1));
    assert(default_layer_state == 8 && !keymap_config.swap_lctl_lgui && !keymap_config.swap_rctl_rgui);
    assert(process_detected_host_os_os_profile(OS_LINUX));
    check(REQUEST(8, 0, 0x7c), REQUEST(8, 0, 0x7c, 1, 1, 0));
    assert(default_layer_state == 8 && keymap_config.swap_lctl_lgui && !keymap_config.swap_rctl_rgui);
    assert(writes == before + 3);
}

int main(void) {
    memset(nv, 0, sizeof(nv));
    memset(nv, 0x44, WH1TEEND_LAYER_META_BYTES);
    test_tap_hold();
    test_os_profile();
    for (unsigned i = 0; i < WH1TEEND_LAYER_META_BYTES; ++i) {
        assert(nv[i] == 0x44);
    }
    puts("Tap-hold and OS profiles: VIA validation, storage, Argos compatibility and session callbacks passed");
}
