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
static unsigned resets;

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

static void eeconfig_init_kb_datablock(void) {
    memset(eeprom, 0, sizeof(eeprom));
    ++resets;
}

typedef uint32_t layer_state_t;
static layer_state_t layer_state;
static unsigned layer_changes;

layer_state_t layer_state_set_layer_meta(layer_state_t state);

// QMK's layer mutation entry point, including the module hook.
static void layer_state_set(layer_state_t state) {
    layer_state = layer_state_set_layer_meta(state);
    ++layer_changes;
}

#include "../layer_meta.c"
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
    const uint8_t want[32] = {8, 0, 0x74, 3, 32, count, 24};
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
    assert(writes == 1 && resets == 1);
    for (uint8_t layer = 0; layer < 32; ++layer) {
        check_name(layer, 0, NULL);
    }
    check_info(32);

    const uint8_t count[32] = {7, 0, 0x76, 1, [31] = 0xac};
    check_reply(32, count, count);
    assert(writes == 2 && eeprom[3] == 1);
    check_info(1);

    const uint8_t name[32] = {7, 0, 0x75, 31, 24, 0xe2, 0x82, 0xac, ' ', 0, 't', 'e', 'x', 't', ' ', 'l', 'a', 'y', 'e', 'r', '!', '1', '2', '3', '4', '5', '6', '7', '8', [31] = 0xbd};
    check_reply(32, name, name);
    assert(writes == 3 && memcmp(eeprom + 779, name + 4, 25) == 0);
    check_name(31, 24, name + 5);
    check_name(0, 0, NULL);
    keyboard_post_init_layer_meta();
    assert(writes == 3 && resets == 1);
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
    assert(writes == 3);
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
    assert(writes == 6 && resets == 2);
    check_info(32);
    check_name(31, 0, NULL);
    eeprom[2] = 1;
    keyboard_post_init_layer_meta();
    assert(writes == 7 && resets == 3);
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
    assert(writes == 8 && resets == 3);  // Host commands and suspend never touch EEPROM.
    puts("Layer metadata: storage, INFO v3, 24-byte names and 32-layer HOST_LAYER passed");
}
