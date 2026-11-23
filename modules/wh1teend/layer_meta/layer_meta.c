// SPDX-License-Identifier: GPL-2.0-or-later
#include <stddef.h>
#include <string.h>

#include "community_modules.h"
#include "dynamic_keymap.h"
#include "eeconfig.h"
#include "via.h"
#include "../via_custom_values.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 0, 0);

enum {
    LAYER_META_VERSION = 1,
    LAYER_NAME_MAX     = 16,
    LAYER_META_INFO    = 0x74,
    LAYER_META_NAME    = 0x75,
    LAYER_META_COUNT   = 0x76,
};

typedef struct {
    uint8_t signature[3];
    uint8_t visible_count;
} layer_meta_header_t;

typedef struct {
    uint8_t len;
    uint8_t utf8[LAYER_NAME_MAX];
} layer_name_t;

static const layer_meta_header_t default_header = {{'L', 'M', LAYER_META_VERSION}, DYNAMIC_KEYMAP_LAYER_COUNT};

_Static_assert(sizeof(layer_meta_header_t) == 4 && sizeof(layer_name_t) == 17, "Unexpected layer metadata layout");
_Static_assert(EECONFIG_KB_DATA_SIZE == sizeof(layer_meta_header_t) + DYNAMIC_KEYMAP_LAYER_COUNT * sizeof(layer_name_t), "Layer metadata must fill the keyboard datablock");
_Static_assert(DYNAMIC_KEYMAP_LAYER_COUNT >= 1 && DYNAMIC_KEYMAP_LAYER_COUNT <= UINT8_MAX, "Layer count must fit in the metadata header");

static bool valid_layer_count(uint8_t count) {
    return count >= 1 && count <= DYNAMIC_KEYMAP_LAYER_COUNT;
}

void keyboard_post_init_layer_meta(void) {
    layer_meta_header_t header;
    eeconfig_read_kb_datablock(&header, 0, sizeof(header));
    if (memcmp(header.signature, default_header.signature, sizeof(header.signature)) != 0 || !valid_layer_count(header.visible_count)) {
        eeconfig_init_kb_datablock();
        eeconfig_update_kb_datablock(&default_header, 0, sizeof(default_header));
    }
}

bool layer_meta_via_custom_value(uint8_t *data) {
    switch (data[2]) {
        case LAYER_META_INFO:
            if (data[0] == id_custom_get_value) {
                data[3] = LAYER_META_VERSION;
                data[4] = DYNAMIC_KEYMAP_LAYER_COUNT;
                eeconfig_read_kb_datablock(data + 5, offsetof(layer_meta_header_t, visible_count), 1);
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
    }
    return false;
}
