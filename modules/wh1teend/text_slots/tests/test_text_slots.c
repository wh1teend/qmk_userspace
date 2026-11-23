// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../post_config.h"

#define ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(major, minor, patch) _Static_assert(major == 1, "Unexpected module API")
#define COMMUNITY_MODULE_ARGOS_ENABLE
#define EECONFIG_SIZE (37 + EECONFIG_USER_DATA_SIZE)
#define VIA_EEPROM_MAGIC_ADDR EECONFIG_SIZE
#define VIA_EEPROM_CONFIG_END (VIA_EEPROM_MAGIC_ADDR + 4)
#define RAW_EPSIZE 32
#define MATRIX_ROWS 6
#define MATRIX_COLS 8
#define DYNAMIC_KEYMAP_LAYER_COUNT 8
#define DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE 8192
#define DYNAMIC_KEYMAP_EEPROM_MAX_ADDR 62904

enum { id_custom_set_value = 0x07, id_custom_get_value = 0x08, id_custom_channel = 0, id_unhandled = 0xff };
typedef struct {
    struct {
        bool pressed;
    } event;
} keyrecord_t;

static uint8_t  eeprom[4096];
static unsigned writes;
static uint8_t  events[5][32];
static unsigned event_count;

static uint32_t eeconfig_read_user_datablock(void *data, uint32_t offset, uint32_t len) {
    assert(offset + len <= sizeof(eeprom));
    memcpy(data, eeprom + offset, len);
    return len;
}

static uint32_t eeconfig_update_user_datablock(const void *data, uint32_t offset, uint32_t len) {
    assert(offset + len <= sizeof(eeprom));
    memcpy(eeprom + offset, data, len);
    ++writes;
    return len;
}

static void raw_hid_send(uint8_t *data, uint8_t len) {
    assert(len == 32 && event_count < 5);
    memcpy(events[event_count++], data, len);
}

#include "../text_slots.c"
#define COMMUNITY_MODULE_TEXT_SLOTS_ENABLE
#include "../../via_custom_values.c"

static uint8_t packet[32];

static void write_report(uint8_t slot, uint8_t offset, uint8_t total, const uint8_t *chunk, bool accepted) {
    uint8_t request[32] = {7, 0, 0x72, slot, offset, total};
    if (chunk != NULL) {
        memcpy(request + 6, chunk, 26);
    }
    memcpy(packet, request, 32);
    via_custom_value_command_kb(packet, 32);
    if (!accepted) {
        request[0] = 0xff;
    }
    assert(memcmp(packet, request, 32) == 0);
}

static void read_report(uint8_t slot, uint8_t offset, uint8_t total, const uint8_t *payload, uint8_t count) {
    uint8_t reply[32] = {8, 0, 0x71, slot, offset, total};
    if (count != 0) {
        memcpy(reply + 6, payload, count);
    }
    memcpy(packet, reply, 5);
    memset(packet + 5, 0xaa, 27);
    via_custom_value_command_kb(packet, 32);
    assert(memcmp(packet, reply, 32) == 0);
}

static void assert_unhandled(uint8_t cmd, uint8_t channel, uint8_t id, uint8_t slot, uint8_t offset, uint8_t len) {
    uint8_t request[32] = {cmd, channel, id, slot, offset};
    memset(request + 5, 0x5a, 27);
    memcpy(packet, request, 32);
    via_custom_value_command_kb(packet, len);
    if (len != 0) {
        request[0] = 0xff;
    }
    assert(memcmp(packet, request, 32) == 0);
}

int main(void) {
    memset(eeprom, 0xa5, sizeof(eeprom));
    keyboard_post_init_text_slots();
    assert(memcmp(eeprom, "TS\x01\x20", 4) == 0);
    for (unsigned i = 4; i < 4068; ++i) {
        assert(eeprom[i] == 0);
    }
    assert(eeprom[4068] == 0xa5);
    assert(writes == 33);
    keyboard_post_init_text_slots();
    assert(writes == 33);

    const uint8_t info[32] = {8, 0, 0x70, 1, 32, 126};
    memcpy(packet, info, 3);
    memset(packet + 3, 0, 29);
    via_custom_value_command_kb(packet, 32);
    assert(memcmp(packet, info, 32) == 0);
    assert_unhandled(8, 1, 0x70, 0, 0, 32);
    assert_unhandled(7, 0, 0x70, 0, 0, 32);
    assert_unhandled(8, 0, 0x73, 0, 0, 32);
    assert_unhandled(8, 0, 0x71, 32, 0, 32);
    assert_unhandled(8, 0, 0x71, 0, 1, 32);
    assert_unhandled(8, 0, 0x70, 0, 0, 31);
    assert_unhandled(8, 0, 0x70, 0, 0, 1);
    assert_unhandled(8, 0, 0x70, 0, 0, 0);
    read_report(31, 0, 0, NULL, 0);

    uint8_t payload[5 * 26];
    for (unsigned i = 0; i < sizeof(payload); ++i) {
        payload[i] = i + 0x80;
    }
    write_report(32, 0, 1, payload, false);
    write_report(31, 0, 127, payload, false);
    write_report(31, 26, 126, payload, false);
    write_report(0, 0, 70, payload, true);
    write_report(31, 0, 126, payload, true);  // restart in another slot
    write_report(0, 26, 70, payload, false);
    write_report(31, 26, 125, payload, false);
    write_report(31, 27, 126, payload, false);
    write_report(31, 52, 126, payload, false);
    write_report(31, 26, 25, payload, false);
    assert(writes == 33);
    read_report(31, 0, 0, NULL, 0);
    for (unsigned offset = 26; offset < 126; offset += 26) {
        write_report(31, offset, 126, payload + offset, true);
        assert(writes == (offset < 104 ? 33 : 34));
    }
    write_report(31, 104, 126, payload + 104, false);
    read_report(31, 0, 126, payload, 26);
    read_report(31, 73, 126, payload + 73, 26);
    read_report(31, 104, 126, payload + 104, 22);
    read_report(31, 126, 126, NULL, 0);
    assert_unhandled(8, 0, 0x71, 31, 127, 32);
    keyboard_post_init_text_slots();
    assert(writes == 34);

    keyrecord_t key = {.event.pressed = true};
    assert(process_record_text_slots(0x7e3f, &key));
    assert(process_record_text_slots(0x7e60, &key));
    assert(!process_record_text_slots(0x7e40, &key));
    assert(event_count == 0);
    assert(!process_record_text_slots(0x7e5f, &key));
    assert(event_count == 5);
    for (unsigned i = 0; i < 5; ++i) {
        uint8_t want[32] = {0xa7, 0x54, 1, 31, 126, i * 26};
        memcpy(want + 6, payload + i * 26, i == 4 ? 22 : 26);
        assert(memcmp(events[i], want, 32) == 0);
    }
    key.event.pressed = false;
    assert(!process_record_text_slots(0x7e5f, &key));
    assert(event_count == 5);
    key.event.pressed = true;
    for (unsigned i = 0; i < 254; ++i) {
        assert(!process_record_text_slots(0x7e40, &key));
    }
    write_report(31, 0, 1, payload, true);
    event_count = 0;
    assert(!process_record_text_slots(0x7e5f, &key));
    assert(event_count == 1 && events[0][2] == 0 && events[0][4] == 1 && events[0][6] == payload[0]);
    write_report(31, 0, 0, NULL, true);
    assert(writes == 36);
    assert(!process_record_text_slots(0x7e5f, &key));
    assert(event_count == 1);
    read_report(31, 0, 0, NULL, 0);

    eeprom[4] = 127;  // corrupt stored record length
    assert_unhandled(8, 0, 0x71, 0, 0, 32);
    assert(!process_record_text_slots(0x7e40, &key));
    assert(event_count == 1);
    puts("Text slots: storage, packet validation, chunking, and event wrap passed");
}
