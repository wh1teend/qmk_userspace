// SPDX-License-Identifier: GPL-2.0-or-later
#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "action_layer.h"
#include "community_modules.h"
#include "dynamic_keymap.h"
#include "eeconfig.h"
#include "timer.h"
#include "via.h"
#include "../via_custom_values.h"
#include "../hid_events.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 0);

enum {
    LAYER_META_STORAGE_VERSION  = 2,
    LAYER_META_PROTOCOL_VERSION = 4,
    LAYER_NAME_MAX              = WH1TEEND_LAYER_NAME_MAX,
    LAYER_META_EVENTS           = 0x73,
    LAYER_META_INFO             = 0x74,
    LAYER_META_NAME             = 0x75,
    LAYER_META_COUNT            = 0x76,
    LAYER_META_HOST_LAYER       = 0x77,
    HOST_LAYER_NONE             = 0xFF,
    LAYER_EVENT_MIN_MS          = 20,
};

typedef struct {
    uint8_t signature[3];
    uint8_t visible_count;
} layer_meta_header_t;

typedef struct {
    uint8_t len;
    uint8_t utf8[LAYER_NAME_MAX];
} layer_name_t;

static const layer_meta_header_t default_header = {{'L', 'M', LAYER_META_STORAGE_VERSION}, DYNAMIC_KEYMAP_LAYER_COUNT};
static uint8_t                   host_layer     = HOST_LAYER_NONE;
static layer_state_t             manual_state;
static bool                      events_enabled;
static bool                      snapshot_pending;
static bool                      event_sent;
static uint8_t                   seq;
static uint32_t                  last_sent_at;
static layer_state_t             last_layers;
static layer_state_t             last_default_layers;

_Static_assert(sizeof(layer_meta_header_t) == 4 && sizeof(layer_name_t) == 25, "Unexpected layer metadata layout");
_Static_assert(WH1TEEND_LAYER_META_BYTES == sizeof(layer_meta_header_t) + DYNAMIC_KEYMAP_LAYER_COUNT * sizeof(layer_name_t) && WH1TEEND_LAYER_META_BYTES <= EECONFIG_KB_DATA_SIZE, "Layer metadata exceeds keyboard EEPROM");
_Static_assert(DYNAMIC_KEYMAP_LAYER_COUNT >= 1 && DYNAMIC_KEYMAP_LAYER_COUNT <= sizeof(layer_state_t) * CHAR_BIT, "Host layers must fit in the layer state");

static bool valid_layer_count(uint8_t count) {
    return count >= 1 && count <= DYNAMIC_KEYMAP_LAYER_COUNT;
}

static uint8_t visible_layer_count(void) {
    uint8_t count;
    eeconfig_read_kb_datablock(&count, offsetof(layer_meta_header_t, visible_count), sizeof(count));
    return count;
}

layer_state_t layer_state_set_layer_meta(layer_state_t state) {
    layer_state_t host_bit = host_layer == HOST_LAYER_NONE ? 0 : (layer_state_t)1 << host_layer;
    // QMK passes the result of operations on the combined mask, not the operation.
    // A cleared host bit clears its manual bit; a still-set host bit cannot prove
    // a manual activation (e.g. MO/TG/TO of the host's exact layer).
    manual_state = state & (~host_bit | manual_state);
    // TO replaces the manual layer state but leaves the host overlay in place.
    return manual_state | host_bit;
}

static void set_host_layer(uint8_t layer) {
    if (layer != host_layer) {
        host_layer = layer;
        layer_state_set(manual_state);
    }
}

void suspend_power_down_layer_meta(void) {
    set_host_layer(HOST_LAYER_NONE);
    events_enabled = false;
    snapshot_pending = false;
}

static void put_le32(uint8_t *p, uint32_t bits) {
    wh1teend_put_le16(p, bits);
    wh1teend_put_le16(p + 2, bits >> 16);
}

bool layer_meta_next_event(uint8_t report[WH1TEEND_EVENT_BYTES]) {
    if (!events_enabled || (!snapshot_pending && last_layers == layer_state && last_default_layers == default_layer_state)) {
        return false;
    }
    uint32_t now = timer_read32();
    if (event_sent && now - last_sent_at < LAYER_EVENT_MIN_MS) {
        return false;
    }

    last_sent_at = now;
    event_sent = true;
    snapshot_pending = false;
    last_layers = layer_state;
    last_default_layers = default_layer_state;
    report[0] = 0xA7;
    report[1] = 'L';
    report[2] = seq++;
    put_le32(report + 3, last_layers);
    put_le32(report + 7, last_default_layers);
    report[11] = get_highest_layer(last_layers | last_default_layers);
    memset(report + 12, 0, WH1TEEND_EVENT_BYTES - 12);
    return true;
}

void keyboard_post_init_layer_meta(void) {
    layer_meta_header_t header;
    eeconfig_read_kb_datablock(&header, 0, sizeof(header));
    if (memcmp(header.signature, default_header.signature, sizeof(header.signature)) != 0 || !valid_layer_count(header.visible_count)) {
        static const layer_name_t empty;
        for (unsigned i = 0; i < DYNAMIC_KEYMAP_LAYER_COUNT; ++i) {
            eeconfig_update_kb_datablock(&empty, sizeof(header) + i * sizeof(empty), sizeof(empty));
        }
        eeconfig_update_kb_datablock(&default_header, 0, sizeof(default_header));
    }
}

bool layer_meta_via_custom_value(uint8_t *data) {
    switch (data[2]) {
        case LAYER_META_EVENTS:
            if (data[0] == id_custom_set_value && data[3] <= 1) {
                bool enabled = data[3];
                if (enabled != events_enabled) {
                    events_enabled = enabled;
                    snapshot_pending = enabled;
                }
                return true;
            }
            break;
        case LAYER_META_INFO:
            if (data[0] == id_custom_get_value) {
                data[3] = LAYER_META_PROTOCOL_VERSION;
                data[4] = DYNAMIC_KEYMAP_LAYER_COUNT;
                data[5] = visible_layer_count();
                data[6] = LAYER_NAME_MAX;
                return true;
            }
            break;
        case LAYER_META_NAME: {
            uint8_t layer = data[3];
            if (layer >= DYNAMIC_KEYMAP_LAYER_COUNT) {
                break;
            }
            uint32_t     address = sizeof(layer_meta_header_t) + layer * sizeof(layer_name_t);
            layer_name_t name;
            if (data[0] == id_custom_get_value) {
                eeconfig_read_kb_datablock(&name, address, sizeof(name));
                if (name.len > LAYER_NAME_MAX) {
                    break;
                }
                data[4] = name.len;
                memcpy(data + 5, name.utf8, name.len);
                memset(data + 5 + name.len, 0, LAYER_NAME_MAX - name.len);
                return true;
            }
            if (data[0] == id_custom_set_value && data[4] <= LAYER_NAME_MAX) {
                name.len = data[4];
                memcpy(name.utf8, data + 5, name.len);
                memset(name.utf8 + name.len, 0, LAYER_NAME_MAX - name.len);
                eeconfig_update_kb_datablock(&name, address, sizeof(name));
                return true;
            }
            break;
        }
        case LAYER_META_COUNT:
            if (data[0] == id_custom_set_value && valid_layer_count(data[3])) {
                eeconfig_update_kb_datablock(data + 3, offsetof(layer_meta_header_t, visible_count), 1);
                return true;
            }
            break;
        case LAYER_META_HOST_LAYER:
            if (data[0] == id_custom_get_value) {
                data[3] = host_layer;
                return true;
            }
            if (data[0] == id_custom_set_value) {
                uint8_t layer = data[3];
                if (layer == HOST_LAYER_NONE || (layer < DYNAMIC_KEYMAP_LAYER_COUNT && layer < visible_layer_count())) {
                    set_host_layer(layer);
                    return true;
                }
            }
            break;
    }
    return false;
}
