// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(major, minor, patch) _Static_assert(major == 1 && minor == 1, "Unexpected module API")
#define DYNAMIC_KEYMAP_LAYER_COUNT 32
#define RAW_EPSIZE 32
#define COMMUNITY_MODULE_LAYER_META_ENABLE
#include "../post_config.h"

enum { id_custom_set_value = 0x07, id_custom_get_value = 0x08, id_custom_channel = 0, id_unhandled = 0xff };

static uint8_t eeprom[EECONFIG_KB_DATA_SIZE];
static unsigned writes;

static uint32_t eeconfig_read_kb_datablock(void *data, uint32_t offset, uint32_t len) {
    assert(offset + len <= sizeof(eeprom));
    memcpy(data, eeprom + offset, len);
    return len;
}

static uint32_t eeconfig_update_kb_datablock(const void *data, uint32_t offset, uint32_t len) {
    assert(offset + len <= sizeof(eeprom));
    memcpy(eeprom + offset, data, len);
    ++writes;
    return len;
}

typedef uint32_t layer_state_t;
static layer_state_t layer_state;
static layer_state_t default_layer_state;
static uint32_t now_ms;
static unsigned sends;
static unsigned queued_text;
static uint8_t last_event[32];

static uint32_t timer_read32(void) {
    return now_ms;
}

static uint8_t get_highest_layer(layer_state_t state) {
    uint8_t layer = 0;
    while (state >>= 1) {
        ++layer;
    }
    return layer;
}

static void raw_hid_send(uint8_t *data, uint8_t len) {
    assert(len == 32);
    memcpy(last_event, data, len);
    ++sends;
}

bool text_slots_next_event(uint8_t packet[32]) {
    if (queued_text == 0) {
        return false;
    }
    --queued_text;
    memset(packet, 0, 32);
    packet[0] = 0xA7;
    packet[1] = 'U';
    return true;
}

bool text_slots_via_custom_value(uint8_t *data) {
    (void)data;
    return false;
}
static unsigned layer_changes;

layer_state_t layer_state_set_layer_meta(layer_state_t state);

// QMK's layer mutation entry point, including the module hook.
static void layer_state_set(layer_state_t state) {
    layer_state = layer_state_set_layer_meta(state);
    ++layer_changes;
}

#include "../layer_meta.c"
#define COMMUNITY_MODULE_TEXT_SLOTS_ENABLE
#include "../../hid_events.c"
#include "../../via_custom_values.c"

static void check_reply(uint8_t length, const uint8_t request[32], const uint8_t expected[32]) {
    uint8_t packet[32];
    memcpy(packet, request, sizeof(packet));
    via_custom_value_command_kb(packet, length);
    assert(memcmp(packet, expected, sizeof(packet)) == 0);
}

static void reject(uint8_t length, uint8_t cmd, uint8_t channel, uint8_t id, uint8_t arg0, uint8_t arg1) {
    const uint8_t req[32]  = {cmd, channel, id, arg0, arg1, [31] = 0xac};
    const uint8_t want[32] = {length == 0 ? cmd : 0xff, channel, id, arg0, arg1, [31] = 0xac};
    check_reply(length, req, want);
}

static void check_info(uint8_t count) {
    const uint8_t req[32]  = {8, 0, 0x74};
    const uint8_t want[32] = {8, 0, 0x74, 4, 32, count, 24};
    check_reply(32, req, want);
}

static void check_name(uint8_t layer, uint8_t len, const uint8_t *name) {
    uint8_t req[32]  = {8, 0, 0x75, layer, [29] = 0xbd};
    uint8_t want[32] = {8, 0, 0x75, layer, len, [29] = 0xbd};
    memset(req + 4, 0xac, 25);
    if (len != 0) {
        memcpy(want + 5, name, len);
    }
    check_reply(32, req, want);
}

static void check_host_layer(uint8_t layer, layer_state_t expected_layers) {
    const uint8_t req[32]  = {8, 0, 0x77, [31] = 0xad};
    const uint8_t want[32] = {8, 0, 0x77, layer, [31] = 0xad};
    check_reply(32, req, want);
    assert(layer_state == expected_layers);
}

static void set_host_layer_request(uint8_t layer) {
    const uint8_t req[32] = {7, 0, 0x77, layer, [31] = 0xad};
    check_reply(32, req, req);
}

int main(void) {
    assert(sizeof(eeprom) == 804);
    memset(eeprom, 0xac, sizeof(eeprom));
    keyboard_post_init_layer_meta();
    assert(memcmp(eeprom, "LM\x02\x20", 4) == 0);
    assert(writes == 33);
    for (uint8_t layer = 0; layer < 32; ++layer) {
        check_name(layer, 0, NULL);
    }
    check_info(32);

    const uint8_t count[32] = {7, 0, 0x76, 1, [31] = 0xac};
    check_reply(32, count, count);
    assert(writes == 34 && eeprom[3] == 1);
    check_info(1);

    const uint8_t name[32] = {7, 0, 0x75, 31, 24, 0xe2, 0x82, 0xac, ' ', 0, 't', 'e', 'x', 't', ' ', 'l', 'a', 'y', 'e', 'r', '!', '1', '2', '3', '4', '5', '6', '7', '8', [31] = 0xbd};
    check_reply(32, name, name);
    assert(writes == 35 && memcmp(eeprom + 779, name + 4, 25) == 0);
    check_name(31, 24, name + 5);
    check_name(0, 0, NULL);
    keyboard_post_init_layer_meta();
    assert(writes == 35);
    check_info(1);
    check_name(31, 24, name + 5);

    reject(32, 8, 0, 0x75, 32, 0);
    reject(32, 7, 0, 0x75, 32, 3);
    reject(32, 7, 0, 0x75, 31, 25);
    reject(32, 7, 0, 0x76, 0, 0);
    reject(32, 7, 0, 0x76, 33, 0);
    reject(32, 8, 0, 0x76, 1, 0);
    reject(32, 7, 0, 0x74, 0, 0);
    reject(32, 8, 0, 0x70, 0, 0);
    reject(32, 8, 1, 0x74, 0, 0);
    reject(31, 8, 0, 0x74, 0, 0);
    reject(1, 8, 0, 0x74, 0, 0);
    reject(0, 8, 0, 0x74, 0, 0);
    assert(writes == 35);
    check_info(1);
    check_name(31, 24, name + 5);

    const uint8_t short_name[32] = {7, 0, 0x75, 31, 3, 0xe2, 0x82, 0xac, [8] = 0xbc};
    check_reply(32, short_name, short_name);
    check_name(31, 3, short_name + 5);
    for (size_t i = 783; i < sizeof(eeprom); ++i) {
        assert(eeprom[i] == 0);
    }
    const uint8_t clear[32] = {7, 0, 0x75, 31, 0, [5] = 0xac};
    check_reply(32, clear, clear);
    check_name(31, 0, NULL);

    eeprom[779] = 25;
    reject(32, 8, 0, 0x75, 31, 0);
    eeprom[3] = 0;
    keyboard_post_init_layer_meta();
    assert(writes == 70);
    check_info(32);
    check_name(31, 0, NULL);
    eeprom[2] = 1;
    keyboard_post_init_layer_meta();
    assert(writes == 103);
    check_info(32);

    layer_state_set(1u << 6);  // An unrelated manually toggled layer.
    check_host_layer(0xff, 0x40);
    set_host_layer_request(0);
    check_host_layer(0, 0x41);
    unsigned changes = layer_changes;
    set_host_layer_request(0);
    assert(layer_changes == changes);
    set_host_layer_request(31);
    check_host_layer(31, 0x80000040u);
    reject(32, 7, 0, 0x77, 32, 0);
    check_host_layer(31, 0x80000040u);
    set_host_layer_request(0xff);
    check_host_layer(0xff, 0x40);
    changes = layer_changes;
    set_host_layer_request(0xff);
    assert(layer_changes == changes);

    layer_state_set(layer_state | (1u << 3));  // Manual on first.
    set_host_layer_request(3);
    check_host_layer(3, 0x48);
    set_host_layer_request(0xff);
    check_host_layer(0xff, 0x48);
    layer_state_set(layer_state & ~(1u << 3));

    set_host_layer_request(3);
    layer_state_set(layer_state | (1u << 3));  // MO(3) press: layer_on.
    check_host_layer(3, 0x48);
    layer_state_set(layer_state & ~(1u << 3));  // MO(3) release: layer_off.
    check_host_layer(3, 0x48);

    layer_state_set(layer_state ^ (1u << 3));  // TG(3): host overlay survives.
    check_host_layer(3, 0x48);
    layer_state_set(layer_state ^ (1u << 2));  // TG(2): independent manual bit.
    check_host_layer(3, 0x4c);
    layer_state_set(1u << 5);  // TO(5): replaces manual state only.
    check_host_layer(3, 0x28);
    set_host_layer_request(0xff);
    check_host_layer(0xff, 0x20);

    check_reply(32, count, count);  // Only layer 0 remains visible.
    reject(32, 7, 0, 0x77, 1, 0);
    reject(32, 9, 0, 0x77, 0, 0);
    check_host_layer(0xff, 0x20);
    set_host_layer_request(0);
    check_host_layer(0, 0x21);
    suspend_power_down_layer_meta();
    check_host_layer(0xff, 0x20);
    changes = layer_changes;
    suspend_power_down_layer_meta();
    assert(layer_changes == changes);
    assert(writes == 104);  // Host-layer commands and suspend never touch EEPROM.

    const uint8_t on[32] = {7, 0, 0x73, 1};
    const uint8_t off[32] = {7, 0, 0x73, 0};
    reject(32, 7, 0, 0x73, 2, 0);
    reject(32, 8, 0, 0x73, 1, 0);
    housekeeping_task_layer_meta();
    assert(sends == 0);
    default_layer_state = 0x40000000u;
    check_reply(32, on, on);
    queued_text = 2;
    housekeeping_task_layer_meta();
    const uint8_t initial[32] = {0xa7, 'L', 0, 0x20, 0, 0, 0, 0, 0, 0, 0x40, 30};
    assert(sends == 1 && memcmp(last_event, initial, 32) == 0);
    check_reply(32, on, on);
    layer_state_set(1u << 10);
    now_ms = 19;
    housekeeping_task_layer_meta();
    assert(sends == 2 && last_event[1] == 'U');
    layer_state_set(1u << 31);
    now_ms = 20;
    housekeeping_task_layer_meta();
    const uint8_t newest[32] = {0xa7, 'L', 1, 0, 0, 0, 0x80, 0, 0, 0, 0x40, 31};
    assert(sends == 3 && memcmp(last_event, newest, 32) == 0);
    housekeeping_task_layer_meta();
    assert(sends == 4 && last_event[1] == 'U');
    now_ms = 40;
    housekeeping_task_layer_meta();
    assert(sends == 4);
    default_layer_state = 1;
    housekeeping_task_layer_meta();
    assert(sends == 5 && last_event[2] == 2 && last_event[7] == 1);
    check_reply(32, off, off);
    now_ms = 60;
    housekeeping_task_layer_meta();
    assert(sends == 5);
    check_reply(32, on, on);
    housekeeping_task_layer_meta();
    assert(sends == 6 && last_event[2] == 3);
    suspend_power_down_layer_meta();
    layer_state_set(0);
    now_ms = 80;
    housekeeping_task_layer_meta();
    assert(sends == 6 && writes == 104);
    puts("Layer metadata: v4 subscription, pacing, HID arbitration, and preserved host-layer behavior passed");
}
