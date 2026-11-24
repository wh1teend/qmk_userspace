// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(major, minor, patch) _Static_assert(major == 1, "Unexpected module API")
#define TEST_HEAP_SIZE (20 * 1024 + 500)
#define EECONFIG_USER_DATA_SIZE (TEST_HEAP_SIZE + 1032)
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

static uint8_t  eeprom[EECONFIG_USER_DATA_SIZE];
static unsigned writes;
static uint32_t last_write;
static uint8_t  events[43][32];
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
    last_write = offset;
    return len;
}

static void raw_hid_send(uint8_t *data, uint8_t len) {
    assert(len == 32 && event_count < 43);
    memcpy(events[event_count++], data, len);
}

#include "../text_slots.c"
#define COMMUNITY_MODULE_TEXT_SLOTS_ENABLE
#include "../../via_custom_values.c"
#include "../../hid_events.c"

static void check_reply(uint8_t len, const uint8_t req[32], const uint8_t want[32]) {
    uint8_t packet[32];
    memcpy(packet, req, sizeof(packet));
    via_custom_value_command_kb(packet, len);
    assert(memcmp(packet, want, sizeof(packet)) == 0);
}

enum reply { OK, INVALID, NO_SPACE };

static void write_report(uint8_t slot, uint16_t offset, uint16_t total, const uint8_t *payload, enum reply result) {
    uint8_t req[32] = {7, 0, 0x72, slot, offset & 255, offset >> 8, total & 255, total >> 8};
    if (payload != NULL) {
        size_t count = total - offset;
        memcpy(req + 8, payload, count < 24 ? count : 24);
    }
    uint8_t want[32];
    memcpy(want, req, sizeof(want));
    if (result != OK) {
        want[0] = 0xff;
        if (result == NO_SPACE) {
            want[3] = 0xfe;
        }
    }
    check_reply(32, req, want);
}

static void read_report(uint8_t slot, uint16_t offset, uint16_t total, const uint8_t *payload) {
    uint8_t req[32] = {8, 0, 0x71, slot, offset & 255, offset >> 8};
    memset(req + 6, 0xa5, 26);
    uint8_t want[32] = {8, 0, 0x71, slot, offset & 255, offset >> 8, total & 255, total >> 8};
    if (offset > total) {
        memcpy(want, req, sizeof(want));
        want[0] = 0xff;
    } else if (offset < total) {
        assert(payload != NULL);
        size_t count = total - offset;
        memcpy(want + 8, payload, count < 24 ? count : 24);
    }
    check_reply(32, req, want);
}

static void check_info(uint16_t free) {
    const uint8_t req[32] = {8, 0, 0x70, [31] = 0xd3};
    const uint8_t want[32] = {8, 0, 0x70, 2, 0, 0, 4, free & 255, free >> 8, TEST_HEAP_SIZE & 255, TEST_HEAP_SIZE >> 8, [31] = 0xd3};
    check_reply(32, req, want);
}

static void fill_slot(uint8_t slot, uint16_t len, const uint8_t *payload) {
    for (uint16_t off = 0; off < len; off += 24) {
        write_report(slot, off, len, payload + off, OK);
    }
}

static void check_slot(uint8_t slot, uint16_t len, const uint8_t *payload) {
    for (uint16_t off = 0; off < len; off += 24) {
        read_report(slot, off, len, payload + off);
    }
    read_report(slot, len, len, NULL);
}

static void reset_store(void) {
    memset(eeprom, 0xa5, sizeof(eeprom));
    keyboard_post_init_text_slots();
    const uint8_t want[] = {'T', 'S', 2, 0, 0, 4, TEST_HEAP_SIZE & 255, TEST_HEAP_SIZE >> 8};
    assert(memcmp(eeprom, want, sizeof(want)) == 0);
    for (size_t i = sizeof(want); i < 1032; ++i) {
        assert(eeprom[i] == 0);
    }
    assert(eeprom[1032] == 0xa5);
    check_info(TEST_HEAP_SIZE);
}

int main(void) {
    reset_store();
    assert(writes == 2 && last_write == 0);
    keyboard_post_init_text_slots();
    assert(writes == 2);
    const uint8_t wrong_channel[32] = {8, 1, 0x70};
    const uint8_t not_handled[32] = {0xff, 1, 0x70};
    check_reply(0, wrong_channel, wrong_channel);
    check_reply(1, wrong_channel, not_handled);
    check_reply(32, wrong_channel, not_handled);

    uint8_t payload[1024];
    for (size_t i = 0; i < sizeof(payload); ++i) {
        payload[i] = (i * 29 + i / 256) & 255;
    }
    fill_slot(255, 7, payload);
    write_report(255, 0, 1024, payload, OK);
    assert(last_write == 1032 + 7);  // The replacement starts after the old record.
    read_report(255, 0, 7, payload);
    check_info(TEST_HEAP_SIZE - 7);
    write_report(255, 0, 1025, NULL, INVALID);
    write_report(255, 25, 1024, NULL, INVALID);
    write_report(254, 24, 1024, NULL, INVALID);
    write_report(255, 24, 1023, NULL, INVALID);
    write_report(255, 257, 256, NULL, INVALID);
    for (uint16_t off = 24; off < 1024; off += 24) {
        write_report(255, off, 1024, payload + off, OK);
    }
    assert(last_write == 8 + 255 * 4);  // Publish only after the last payload write.
    write_report(255, 1008, 1024, NULL, INVALID);
    check_slot(255, 1024, payload);
    read_report(255, 733, 1024, payload + 733);
    read_report(255, 1025, 1024, NULL);
    check_info(TEST_HEAP_SIZE - 1024);
    write_report(255, 0, 45, payload + 1, OK);
    keyboard_post_init_text_slots();  // Restart discards a partial replacement.
    write_report(255, 24, 45, NULL, INVALID);
    check_slot(255, 1024, payload);

    keyrecord_t key = {.event.pressed = true};
    assert(process_record_text_slots(0x7e3f, &key));
    assert(process_record_text_slots(0x7f40, &key));
    assert(!process_record_text_slots(0x7e40, &key));
    assert(event_count == 0);
    assert(!process_record_text_slots(0x7f3f, &key));
    assert(event_count == 0);  // Press does not send.
    housekeeping_task_text_slots();
    assert(event_count == 1);
    write_report(255, 0, 0, NULL, OK);  // Queued text remains the original snapshot.
    for (unsigned i = 1; i < 43; ++i) {
        housekeeping_task_text_slots();
        assert(event_count == i + 1);
    }
    for (unsigned i = 0; i < 43; ++i) {
        unsigned off = i * 24;
        uint8_t want[32] = {0xa7, 0x55, 1, 255, 0, 4, off & 255, off >> 8};
        memcpy(want + 8, payload + off, i == 42 ? 16 : 24);
        assert(memcmp(events[i], want, 32) == 0);
    }
    key.event.pressed = false;
    assert(!process_record_text_slots(0x7f3f, &key));
    housekeeping_task_text_slots();
    assert(event_count == 43);
    // The clear during emission already removed the committed text.
    read_report(255, 0, 0, NULL);
    check_info(TEST_HEAP_SIZE);

    event_count = 0;
    key.event.pressed = true;
    for (uint8_t slot = 0; slot < 5; ++slot) {
        uint8_t byte = 'a' + slot;
        fill_slot(slot, 1, &byte);
        assert(!process_record_text_slots(0x7e40 + slot, &key));
    }
    assert(event_count == 0);
    housekeeping_task_text_slots();
    assert(event_count == 1);
    // The fifth press was dropped, but a new one fits once the oldest event drains.
    assert(!process_record_text_slots(0x7e44, &key));
    for (unsigned i = 1; i < 5; ++i) {
        housekeeping_task_text_slots();
        assert(event_count == i + 1);
    }
    housekeeping_task_text_slots();
    assert(event_count == 5);
    for (uint8_t i = 0; i < 5; ++i) {
        uint8_t want[32] = {0xa7, 0x55, i < 4 ? i + 2 : 7, i, 1, 0, 0, 0, 'a' + i};
        assert(memcmp(events[i], want, 32) == 0);
    }

    reset_store();
    for (uint8_t slot = 0; slot < 20; ++slot) {
        payload[0] = slot;
        fill_slot(slot, 1024, payload);
    }
    check_info(500);
    write_report(0, 0, 600, NULL, NO_SPACE);  // Cannot reclaim old payload before publishing.
    write_report(1, 0, 0, NULL, OK);
    fill_slot(21, 600, payload);
    assert(slots[21].offset == 1024 && slots[2].offset == 2048);  // Hole reuse, no relocation.
    check_info(924);
    write_report(22, 0, 800, payload, OK);  // 424-byte hole + 500 tail, compaction required.
    assert(slots[2].offset == 1624 && slots[22].len == 0);
    check_info(924);
    for (uint16_t off = 24; off < 800; off += 24) {
        write_report(22, off, 800, payload + off, OK);
    }
    check_info(124);
    check_slot(22, 800, payload);
    check_slot(21, 600, payload);
    for (uint8_t slot = 2; slot < 20; ++slot) {
        payload[0] = slot;
        check_slot(slot, 1024, payload);
    }
    write_report(254, 0, 121, payload, OK);
    write_report(1, 0, 200, NULL, NO_SPACE);
    write_report(254, 24, 121, NULL, INVALID);
    check_info(124);
    write_report(254, 0, 121, payload, OK);
    write_report(1, 0, 0, NULL, OK);
    write_report(254, 24, 121, NULL, INVALID);

    reset_store();
    for (unsigned slot = 0; slot < 256; ++slot) {
        uint8_t byte = slot;
        fill_slot(slot, 1, &byte);
    }
    keyboard_post_init_text_slots();
    check_info(TEST_HEAP_SIZE - 256);
    for (unsigned slot = 0; slot < 256; ++slot) {
        uint8_t byte = slot;
        check_slot(slot, 1, &byte);
    }
    puts("Text slots v2: staged storage, compaction, 1024-byte events, snapshots, paced FIFO and overflow passed");
}
