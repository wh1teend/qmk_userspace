// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(major, minor, patch) _Static_assert(major == 1, "Unexpected module API")
#define DYNAMIC_KEYMAP_LAYER_COUNT 8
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
    const uint8_t want[32] = {8, 0, 0x74, 1, 8, count, 16};
    check_reply(32, req, want);
}

static void check_name(uint8_t layer, uint8_t len, const uint8_t *name) {
    uint8_t req[32]  = {8, 0, 0x75, layer, [21] = 0xbd};
    uint8_t want[32] = {8, 0, 0x75, layer, len, [21] = 0xbd};
    memset(req + 4, 0xac, 17);
    if (len != 0) {
        memcpy(want + 5, name, len);
    }
    check_reply(32, req, want);
}

int main(void) {
    assert(sizeof(eeprom) == 140);
    memset(eeprom, 0xac, sizeof(eeprom));
    keyboard_post_init_layer_meta();
    assert(memcmp(eeprom, "LM\x01\x08", 4) == 0);
    assert(writes == 1 && resets == 1);
    for (uint8_t layer = 0; layer < 8; ++layer) {
        check_name(layer, 0, NULL);
    }
    check_info(8);

    const uint8_t count[32] = {7, 0, 0x76, 1, [31] = 0xac};
    check_reply(32, count, count);
    assert(writes == 2 && eeprom[3] == 1);
    check_info(1);

    const uint8_t name[32] = {7, 0, 0x75, 7, 16, 0xe2, 0x82, 0xac, ' ', 0, 't', 'e', 'x', 't', ' ', 'l', 'a', 'y', 'e', 'r', '!', [31] = 0xbd};
    check_reply(32, name, name);
    assert(writes == 3 && memcmp(eeprom + 123, name + 4, 17) == 0);
    check_name(7, 16, name + 5);
    check_name(0, 0, NULL);
    keyboard_post_init_layer_meta();
    assert(writes == 3 && resets == 1);
    check_info(1);
    check_name(7, 16, name + 5);

    reject(32, 8, 0, 0x75, 8, 0);
    reject(32, 7, 0, 0x75, 8, 3);
    reject(32, 7, 0, 0x75, 7, 17);
    reject(32, 7, 0, 0x76, 0, 0);
    reject(32, 7, 0, 0x76, 9, 0);
    reject(32, 8, 0, 0x76, 1, 0);
    reject(32, 7, 0, 0x74, 0, 0);
    reject(32, 8, 0, 0x70, 0, 0);
    reject(32, 8, 1, 0x74, 0, 0);
    reject(31, 8, 0, 0x74, 0, 0);
    reject(1, 8, 0, 0x74, 0, 0);
    reject(0, 8, 0, 0x74, 0, 0);
    assert(writes == 3);
    check_info(1);
    check_name(7, 16, name + 5);

    const uint8_t short_name[32] = {7, 0, 0x75, 7, 3, 0xe2, 0x82, 0xac, [8] = 0xbc};
    check_reply(32, short_name, short_name);
    check_name(7, 3, short_name + 5);
    for (size_t i = 127; i < sizeof(eeprom); ++i) {
        assert(eeprom[i] == 0);
    }
    const uint8_t clear[32] = {7, 0, 0x75, 7, 0, [5] = 0xac};
    check_reply(32, clear, clear);
    check_name(7, 0, NULL);

    eeprom[123] = 17;
    reject(32, 8, 0, 0x75, 7, 0);
    eeprom[3] = 0;
    keyboard_post_init_layer_meta();
    assert(writes == 6 && resets == 2);
    check_info(8);
    check_name(7, 0, NULL);
    eeprom[2] = 2;
    keyboard_post_init_layer_meta();
    assert(writes == 7 && resets == 3);
    check_info(8);
    puts("Layer metadata: header, INFO, name and count validation, and isolated dispatch passed");
}
