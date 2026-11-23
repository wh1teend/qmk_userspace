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

#ifdef ENCODER_MAP_ENABLE
#    include "encoder.h"
#endif

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 0, 0);

enum {
    SLOT_VERSION = 1,
    SLOT_COUNT   = 32,
    SLOT_MAX_LEN = 126,
    PACKET_LEN   = 32,
    PAYLOAD_AT   = 6,
    CHUNK_LEN    = PACKET_LEN - PAYLOAD_AT,
    SLOT_INFO    = 0x70,
    SLOT_READ    = 0x71,
    SLOT_WRITE   = 0x72,
};

typedef struct {
    uint8_t len;
    uint8_t utf8[SLOT_MAX_LEN];
} slot_record_t;

static const uint8_t storage_header[] = {'T', 'S', SLOT_VERSION, SLOT_COUNT};
static slot_record_t staged;
static uint8_t       staged_slot;
static uint8_t       next_offset;
static uint8_t       next_event_id;

_Static_assert(TS_0 == 0x7E40 && TS_31 == 0x7E5F && TS_31 - TS_0 + 1 == SLOT_COUNT, "Unexpected text slot keycode range");
_Static_assert(PACKET_LEN == RAW_EPSIZE && CHUNK_LEN == 26, "Unexpected raw HID report size");
_Static_assert(sizeof(storage_header) == 4 && sizeof(slot_record_t) == 127, "Unexpected text slot storage layout");
_Static_assert(EECONFIG_USER_DATA_SIZE >= 4096 && sizeof(storage_header) + SLOT_COUNT * sizeof(slot_record_t) <= EECONFIG_USER_DATA_SIZE, "Text slots must fit in the user datablock");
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
#ifdef DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE
#    ifdef COMMUNITY_MODULE_ARGOS_ENABLE
// Argos uses the maximum address itself as its storage base.
_Static_assert(DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR + DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE <= DYNAMIC_KEYMAP_EEPROM_MAX_ADDR, "Dynamic macros overlap Argos storage");
#    else
_Static_assert(DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR + DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE <= DYNAMIC_KEYMAP_EEPROM_MAX_ADDR + 1u, "Dynamic macros exceed the dynamic keymap region");
#    endif
#endif

static uint32_t record_offset(uint8_t slot) {
    return sizeof(storage_header) + slot * sizeof(slot_record_t);
}

void keyboard_post_init_text_slots(void) {
    uint8_t header[sizeof(storage_header)];
    eeconfig_read_user_datablock(header, 0, sizeof(header));
    if (memcmp(header, storage_header, sizeof(header)) == 0) {
        return;
    }

    static const slot_record_t empty;
    for (uint8_t slot = 0; slot < SLOT_COUNT; ++slot) {
        eeconfig_update_user_datablock(&empty, record_offset(slot), sizeof(empty));
    }
    eeconfig_update_user_datablock(storage_header, 0, sizeof(storage_header));
}

static uint8_t slot_length(uint32_t address) {
    uint8_t len;
    eeconfig_read_user_datablock(&len, address, sizeof(len));
    return len;
}

static uint8_t chunk_length(uint8_t remaining) {
    return remaining < CHUNK_LEN ? remaining : CHUNK_LEN;
}

static void read_chunk(uint8_t *payload, uint32_t address, uint8_t offset, uint8_t count) {
    if (count != 0) {
        eeconfig_read_user_datablock(payload, address + offsetof(slot_record_t, utf8) + offset, count);
    }
    if (count < CHUNK_LEN) {
        memset(payload + count, 0, CHUNK_LEN - count);
    }
}

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (length == 0) {
        return;
    }
    if (length != PACKET_LEN || data[1] != id_custom_channel) {
        data[0] = id_unhandled;
        return;
    }
    if (data[2] == SLOT_INFO && data[0] == id_custom_get_value) {
        data[3] = SLOT_VERSION;
        data[4] = SLOT_COUNT;
        data[5] = SLOT_MAX_LEN;
        return;
    }

    uint8_t slot   = data[3];
    uint8_t offset = data[4];
    if (slot < SLOT_COUNT) {
        if (data[2] == SLOT_READ && data[0] == id_custom_get_value) {
            uint32_t address = record_offset(slot);
            uint8_t  len     = slot_length(address);
            if (len <= SLOT_MAX_LEN && offset <= len) {
                data[5] = len;
                read_chunk(data + PAYLOAD_AT, address, offset, chunk_length(len - offset));
                return;
            }
        } else if (data[2] == SLOT_WRITE && data[0] == id_custom_set_value) {
            uint8_t len = data[5];
            if (len <= SLOT_MAX_LEN && offset <= len && (offset == 0 || (offset == next_offset && slot == staged_slot && len == staged.len))) {
                if (offset == 0) {
                    staged_slot = slot;
                    staged.len  = len;
                }
                uint8_t count = chunk_length(len - offset);
                memcpy(staged.utf8 + offset, data + PAYLOAD_AT, count);
                next_offset = offset + count;
                if (next_offset == len) {
                    memset(staged.utf8 + len, 0, SLOT_MAX_LEN - len);
                    eeconfig_update_user_datablock(&staged, record_offset(slot), sizeof(staged));
                    next_offset = 0;
                }
                return;
            }
        }
    }
    data[0] = id_unhandled;
}

bool process_record_text_slots(uint16_t keycode, keyrecord_t *record) {
    if (keycode < TS_0 || keycode > TS_31) {
        return true;
    }
    if (record->event.pressed) {
        uint8_t  slot     = keycode - TS_0;
        uint8_t  event_id = next_event_id++;
        uint32_t address  = record_offset(slot);
        uint8_t  len      = slot_length(address);
        if (len != 0 && len <= SLOT_MAX_LEN) {
            uint8_t packet[PACKET_LEN];
            packet[0] = 0xA7;
            packet[1] = 'T';
            packet[2] = event_id;
            packet[3] = slot;
            packet[4] = len;
            for (uint8_t offset = 0; offset < len; offset += CHUNK_LEN) {
                packet[5] = offset;
                read_chunk(packet + PAYLOAD_AT, address, offset, chunk_length(len - offset));
                raw_hid_send(packet, sizeof(packet));
            }
        }
    }
    return false;
}
