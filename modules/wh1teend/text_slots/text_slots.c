// SPDX-License-Identifier: GPL-2.0-or-later

#include <string.h>

#include "community_modules.h"
#include "dynamic_keymap.h"
#include "eeprom.h"
#include "introspection.h"
#include "nvm_eeprom_eeconfig_internal.h"
#include "nvm_eeprom_via_internal.h"
#include "raw_hid.h"
#include "usb_descriptor.h"
#include "via.h"
#include "../via_custom_values.h"

#ifdef ENCODER_MAP_ENABLE
#    include "encoder.h"
#endif

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 0, 0);

enum {
    SLOT_VERSION = 2,
    SLOT_COUNT   = 256,
    SLOT_MAX_LEN = 1024,
    PACKET_LEN   = 32,
    PAYLOAD_AT   = 8,
    CHUNK_LEN    = PACKET_LEN - PAYLOAD_AT,
    SLOT_INFO    = 0x70,
    SLOT_READ    = 0x71,
    SLOT_WRITE   = 0x72,
    SLOT_NOSPACE = 0xFE,
    EVENT_QUEUE_SIZE = 4,
};

typedef struct {
    uint16_t offset;
    uint16_t len;
} slot_entry_t;

enum {
    HEADER_SIZE = 8,
    HEAP_START  = HEADER_SIZE + SLOT_COUNT * sizeof(slot_entry_t),
    HEAP_SIZE   = EECONFIG_USER_DATA_SIZE - HEAP_START,
};

typedef struct {
    uint16_t len;
    uint8_t  id;
    uint8_t  slot;
    uint8_t  payload[SLOT_MAX_LEN];
} text_event_t;

static const uint8_t storage_header[HEADER_SIZE] = {'T', 'S', SLOT_VERSION, (uint8_t)SLOT_COUNT, SLOT_MAX_LEN & 0xFF, SLOT_MAX_LEN >> 8, HEAP_SIZE & 0xFF, HEAP_SIZE >> 8};

// Cache the table and its sorted live-slot order; payloads stay in EEPROM.
static slot_entry_t slots[SLOT_COUNT];
static uint8_t      live_slots[SLOT_COUNT];
static uint16_t     live_count;
static uint16_t     heap_free;
static slot_entry_t staged;
static uint16_t     next_offset;
static uint8_t      staged_slot;
static uint8_t      next_event_id;

static text_event_t event_queue[EVENT_QUEUE_SIZE];
static uint16_t     event_offset;
static uint8_t      event_head;
static uint8_t      event_queue_count;

_Static_assert(TS_0 == 0x7E40 && TS_255 == 0x7F3F && TS_255 - TS_0 + 1 == SLOT_COUNT, "Unexpected text slot keycode range");
_Static_assert(PACKET_LEN == RAW_EPSIZE && CHUNK_LEN == 24, "Unexpected raw HID report size");
_Static_assert(sizeof(slot_entry_t) == 4 && EECONFIG_USER_DATA_SIZE <= UINT16_MAX && HEAP_SIZE >= 20 * 1024, "Unexpected text slot storage layout");
_Static_assert(VIA_EEPROM_MAGIC_ADDR >= EECONFIG_SIZE, "VIA overlaps QMK configuration storage");

// QMK's dynamic keymap NVM offsets are private to nvm_dynamic_keymap.c.
#ifndef DYNAMIC_KEYMAP_EEPROM_ADDR
#    define DYNAMIC_KEYMAP_EEPROM_ADDR VIA_EEPROM_CONFIG_END
#endif
#ifndef DYNAMIC_KEYMAP_ENCODER_EEPROM_ADDR
#    define DYNAMIC_KEYMAP_ENCODER_EEPROM_ADDR (DYNAMIC_KEYMAP_EEPROM_ADDR + DYNAMIC_KEYMAP_LAYER_COUNT * MATRIX_ROWS * MATRIX_COLS * 2)
#endif
#ifndef DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR
#    ifdef ENCODER_MAP_ENABLE
#        define DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR (DYNAMIC_KEYMAP_ENCODER_EEPROM_ADDR + DYNAMIC_KEYMAP_LAYER_COUNT * NUM_ENCODERS * 4)
#    else
#        define DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR DYNAMIC_KEYMAP_ENCODER_EEPROM_ADDR
#    endif
#endif
#ifndef DYNAMIC_KEYMAP_EEPROM_MAX_ADDR
#    define DYNAMIC_KEYMAP_EEPROM_MAX_ADDR (TOTAL_EEPROM_BYTE_COUNT - 1)
#endif
_Static_assert(DYNAMIC_KEYMAP_EEPROM_ADDR >= VIA_EEPROM_CONFIG_END, "Dynamic keymap overlaps VIA configuration storage");
_Static_assert(DYNAMIC_KEYMAP_ENCODER_EEPROM_ADDR >= DYNAMIC_KEYMAP_EEPROM_ADDR + DYNAMIC_KEYMAP_LAYER_COUNT * MATRIX_ROWS * MATRIX_COLS * 2, "Encoder map overlaps dynamic keymap");
_Static_assert(DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR >= DYNAMIC_KEYMAP_ENCODER_EEPROM_ADDR, "Dynamic macros overlap encoder map");
#ifdef COMMUNITY_MODULE_ARGOS_ENABLE
_Static_assert(DYNAMIC_KEYMAP_LAYER_COUNT == 32 && MAX_LAYER == 32 && sizeof(layer_state_t) == 4, "Expanded layers require the 32-bit layer mask");
_Static_assert(ARGOS_RGB_MATRIX_ENTRIES == RGBLIGHT_LED_COUNT * DYNAMIC_KEYMAP_LAYER_COUNT && ARGOS_TAP_DANCE_ENTRIES == 255, "Argos capacity overrides did not take effect");
_Static_assert(DYNAMIC_KEYMAP_MACRO_COUNT == 128 && DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE == 16384, "VIA macro capacity overrides did not take effect");
_Static_assert(DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR + DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE + WH1TEEND_EEPROM_HEADROOM == DYNAMIC_KEYMAP_EEPROM_MAX_ADDR, "Incorrect EEPROM budget or headroom");
_Static_assert(DYNAMIC_KEYMAP_EEPROM_MAX_ADDR + ARGOS_EEPROM_SIZE_CALC + 1 == TOTAL_EEPROM_BYTE_COUNT, "Argos storage does not fit EEPROM");
#elif defined(DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE)
_Static_assert(DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR + DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE <= DYNAMIC_KEYMAP_EEPROM_MAX_ADDR + 1u, "Dynamic macros exceed the dynamic keymap region");
#endif

static uint16_t load_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static void store_le16(uint8_t *p, uint16_t value) {
    p[0] = value;
    p[1] = value >> 8;
}

static slot_entry_t *entry_at(uint16_t i) {
    return &slots[live_slots[i]];
}

static void persist_entry(uint8_t slot, slot_entry_t entry) {
    eeconfig_update_user_datablock(&entry, HEADER_SIZE + slot * sizeof(entry), sizeof(entry));
    slots[slot] = entry;
}

static void insert_live(uint8_t slot) {
    uint16_t i = live_count;
    while (i != 0 && entry_at(i - 1)->offset > slots[slot].offset) {
        live_slots[i] = live_slots[i - 1];
        --i;
    }
    live_slots[i] = slot;
    ++live_count;
}

void keyboard_post_init_text_slots(void) {
    uint8_t header[HEADER_SIZE];
    live_count = 0;
    heap_free = HEAP_SIZE;
    next_offset = 0;
    event_head = 0;
    event_queue_count = 0;
    event_offset = 0;
    eeconfig_read_user_datablock(header, 0, sizeof(header));
    if (memcmp(header, storage_header, sizeof(header)) != 0) {
        memset(slots, 0, sizeof(slots));
        eeconfig_update_user_datablock(slots, HEADER_SIZE, sizeof(slots));
        eeconfig_update_user_datablock(storage_header, 0, sizeof(storage_header));
        return;
    }

    eeconfig_read_user_datablock(slots, HEADER_SIZE, sizeof(slots));
    for (uint16_t i = 0; i < SLOT_COUNT; ++i) {
        if (slots[i].len != 0) {
            insert_live(i);
        }
    }
    uint16_t end = 0;
    uint16_t kept = 0;
    for (uint16_t i = 0; i < live_count; ++i) {
        uint8_t slot = live_slots[i];
        slot_entry_t entry = slots[slot];
        if (entry.len > SLOT_MAX_LEN || (uint32_t)entry.offset + entry.len > HEAP_SIZE || entry.offset < end) {
            persist_entry(slot, (slot_entry_t){0});
            continue;
        }
        end = entry.offset + entry.len;
        heap_free -= entry.len;
        live_slots[kept++] = slot;
    }
    live_count = kept;
}

static uint8_t chunk_length(uint16_t remaining) {
    return remaining < CHUNK_LEN ? remaining : CHUNK_LEN;
}

static void read_chunk(uint8_t *payload, uint16_t offset, uint8_t count) {
    if (count != 0) {
        eeconfig_read_user_datablock(payload, HEAP_START + offset, count);
    }
    if (count < CHUNK_LEN) {
        memset(payload + count, 0, CHUNK_LEN - count);
    }
}

static uint16_t allocate(uint16_t len) {
    uint16_t pos = 0;
    for (uint16_t i = 0; i < live_count; ++i) {
        const slot_entry_t *entry = entry_at(i);
        if (entry->offset - pos >= len) {
            return pos;
        }
        pos = entry->offset + entry->len;
    }
    if (HEAP_SIZE - pos >= len) {
        return pos;
    }

    // Compaction is synchronous with HID and key processing. Copy left in order,
    // updating each record only after its copy; this is not a power-loss journal.
    pos = 0;
    uint8_t chunk[64];
    for (uint16_t i = 0; i < live_count; ++i) {
        const slot_entry_t *entry = entry_at(i);
        if (entry->offset != pos) {
            for (uint16_t done = 0; done < entry->len;) {
                uint16_t remaining = entry->len - done;
                uint8_t count = remaining < sizeof(chunk) ? remaining : sizeof(chunk);
                eeconfig_read_user_datablock(chunk, HEAP_START + entry->offset + done, count);
                eeconfig_update_user_datablock(chunk, HEAP_START + pos + done, count);
                done += count;
            }
            persist_entry(live_slots[i], (slot_entry_t){pos, entry->len});
        }
        pos += entry->len;
    }
    return pos;
}

static void commit(uint8_t slot, slot_entry_t entry) {
    slot_entry_t previous = slots[slot];
    if (previous.len != 0) {
        uint16_t i = 0;
        while (live_slots[i] != slot) {
            ++i;
        }
        --live_count;
        memmove(live_slots + i, live_slots + i + 1, live_count - i);
    }
    if (entry.len != 0 || previous.len != 0) {
        persist_entry(slot, entry);
        heap_free += previous.len - entry.len;
        if (entry.len != 0) {
            insert_live(slot);
        }
    }
}

bool text_slots_via_custom_value(uint8_t *data) {
    if (data[2] == SLOT_INFO && data[0] == id_custom_get_value) {
        data[3] = SLOT_VERSION;
        data[4] = (uint8_t)SLOT_COUNT; // 0 encodes 256.
        store_le16(data + 5, SLOT_MAX_LEN);
        store_le16(data + 7, heap_free);
        store_le16(data + 9, HEAP_SIZE);
        return true;
    }

    uint8_t slot = data[3];
    uint16_t offset = load_le16(data + 4);
    if (data[2] == SLOT_READ && data[0] == id_custom_get_value) {
        const slot_entry_t *entry = &slots[slot];
        if (offset <= entry->len) {
            store_le16(data + 6, entry->len);
            read_chunk(data + PAYLOAD_AT, entry->offset + offset, chunk_length(entry->len - offset));
            return true;
        }
    } else if (data[2] == SLOT_WRITE && data[0] == id_custom_set_value) {
        uint16_t len = load_le16(data + 6);
        if (len > SLOT_MAX_LEN || offset > len) {
            return false;
        }
        if (offset == 0) {
            next_offset = 0;
            if (len == 0) {
                commit(slot, (slot_entry_t){0});
                return true;
            }
            if (len > heap_free) {
                data[0] = id_unhandled;
                data[3] = SLOT_NOSPACE;
                return true;
            }
            staged_slot = slot;
            staged = (slot_entry_t){allocate(len), len};
        } else if (offset != next_offset || slot != staged_slot || len != staged.len) {
            return false;
        }
        uint8_t count = chunk_length(len - offset);
        eeconfig_update_user_datablock(data + PAYLOAD_AT, HEAP_START + staged.offset + offset, count);
        next_offset = offset + count;
        if (next_offset == len) {
            commit(slot, staged);
            next_offset = 0;
        }
        return true;
    }
    return false;
}

bool process_record_text_slots(uint16_t keycode, keyrecord_t *record) {
    if (keycode < TS_0 || keycode > TS_255) {
        return true;
    }
    if (record->event.pressed) {
        uint8_t slot = keycode - TS_0;
        uint8_t id = next_event_id++;
        const slot_entry_t *entry = &slots[slot];
        // Drop the new press if four events are already queued, including the active one.
        if (entry->len != 0 && event_queue_count < EVENT_QUEUE_SIZE) {
            text_event_t *event = &event_queue[(event_head + event_queue_count) % EVENT_QUEUE_SIZE];
            event->len = entry->len;
            event->id = id;
            event->slot = slot;
            // Snapshot at press time so VIA writes and compaction stay independent.
            eeconfig_read_user_datablock(event->payload, HEAP_START + entry->offset, entry->len);
            ++event_queue_count;
        }
    }
    return false;
}

void housekeeping_task_text_slots(void) {
    if (event_queue_count == 0) {
        return;
    }

    const text_event_t *event = &event_queue[event_head];
    uint8_t packet[PACKET_LEN];
    packet[0] = 0xA7;
    packet[1] = 'U';
    packet[2] = event->id;
    packet[3] = event->slot;
    store_le16(packet + 4, event->len);
    store_le16(packet + 6, event_offset);
    uint8_t count = chunk_length(event->len - event_offset);
    memcpy(packet + PAYLOAD_AT, event->payload + event_offset, count);
    if (count < CHUNK_LEN) {
        memset(packet + PAYLOAD_AT + count, 0, CHUNK_LEN - count);
    }
    // ChibiOS can block while sending; yield to the scan loop after each report.
    raw_hid_send(packet, sizeof(packet));

    event_offset += count;
    if (event_offset == event->len) {
        event_offset = 0;
        event_head = (event_head + 1) % EVENT_QUEUE_SIZE;
        --event_queue_count;
    }
}
