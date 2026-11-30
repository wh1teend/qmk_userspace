// SPDX-License-Identifier: GPL-2.0-or-later
#include <string.h>

#include "action_layer.h"
#include "community_modules.h"
#include "eeconfig.h"
#include "keyboard.h"
#include "introspection.h"
#include "keycode_config.h"
#include "os_detection.h"
#include "quantum.h"
#include "../via_custom_values.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 0, 0);

enum { BASE = WH1TEEND_LAYER_META_BYTES + WH1TEEND_TAP_HOLD_BYTES };

typedef struct {
    uint8_t enabled;
    uint8_t swap;
    uint8_t layer;
} os_profile_t;

typedef struct {
    uint8_t      version;
    os_profile_t profiles[WH1TEEND_OS_PROFILE_COUNT];
} os_storage_t;

static os_storage_t storage;
static os_variant_t os;
static bool applied;
static bool remap;
static bool remapped;
static bool default_overridden;
static layer_state_t saved_default;
#ifdef MAGIC_ENABLE
static bool processing_magic;
#endif

_Static_assert(OS_UNSURE == WH1TEEND_HOST_OS_UNSURE && OS_LINUX == WH1TEEND_HOST_OS_LINUX && OS_WINDOWS == WH1TEEND_HOST_OS_WINDOWS && OS_MACOS == WH1TEEND_HOST_OS_MACOS && OS_IOS == WH1TEEND_HOST_OS_IOS, "OS profile wire IDs changed");
_Static_assert(sizeof(os_profile_t) == WH1TEEND_OS_PROFILE_SIZE && sizeof(storage) == WH1TEEND_OS_PROFILE_BYTES && BASE + sizeof(storage) == EECONFIG_KB_DATA_SIZE, "OS profiles exceed keyboard EEPROM");
_Static_assert(OS_ZOOM_OUT == WH1TEEND_OS_KEY_KEYCODE_BASE && OS_REDO - OS_ZOOM_OUT + 1 == WH1TEEND_OS_KEY_COUNT, "OS key keycodes changed");

// The shortcut each OS key sent on press, released as sent even if the detected host changes meanwhile.
static uint16_t held[WH1TEEND_OS_KEY_COUNT];

static bool valid_profile(os_profile_t profile) {
    return profile.enabled <= WH1TEEND_OS_PROFILE_FLAG_ON && profile.swap <= WH1TEEND_OS_PROFILE_FLAG_ON && (profile.layer == WH1TEEND_OS_PROFILE_KEEP_LAYER || profile.layer < DYNAMIC_KEYMAP_LAYER_COUNT);
}

void keyboard_post_init_os_profile(void) {
    eeconfig_read_kb_datablock(&storage, BASE, sizeof(storage));
    if (storage.version != WH1TEEND_OS_PROFILE_VERSION) {
        storage = (os_storage_t){.version = WH1TEEND_OS_PROFILE_VERSION};
        for (unsigned i = 0; i < WH1TEEND_OS_PROFILE_COUNT; ++i) {
            storage.profiles[i].layer = WH1TEEND_OS_PROFILE_KEEP_LAYER;
        }
        eeconfig_update_kb_datablock(&storage, BASE, sizeof(storage));
    } else {
        for (unsigned i = 0; i < WH1TEEND_OS_PROFILE_COUNT; ++i) {
            if (!valid_profile(storage.profiles[i])) {
                storage.profiles[i] = (os_profile_t){.layer = WH1TEEND_OS_PROFILE_KEEP_LAYER};
            }
        }
    }
}

static void set_swap(bool swap) {
    keymap_config.swap_lctl_lgui = swap;
    keymap_config.swap_rctl_rgui = swap;
}

static void apply_profile(os_variant_t detected) {
    if (!is_keyboard_master() || (unsigned)detected >= WH1TEEND_OS_PROFILE_COUNT) {
        return;
    }
    os = detected;
    os_profile_t profile = storage.profiles[os];
    if (profile.enabled) {
        remapped = true;
        remap = profile.swap;
        set_swap(remap);
    } else if (remapped) {
        keymap_config_t saved;
        eeconfig_read_keymap(&saved);
        keymap_config.swap_lctl_lgui = saved.swap_lctl_lgui;
        keymap_config.swap_rctl_rgui = saved.swap_rctl_rgui;
        remapped = false;
    }

    if (profile.enabled && profile.layer != WH1TEEND_OS_PROFILE_KEEP_LAYER) {
        if (!default_overridden) {
            saved_default = default_layer_state;
        }
        default_overridden = true;
        default_layer_set((layer_state_t)1 << profile.layer);
    } else if (default_overridden) {
        default_overridden = false;
        default_layer_set(saved_default);
    }
    applied = profile.enabled;
}

bool process_detected_host_os_os_profile(os_variant_t detected) {
    apply_profile(detected);
    return true;
}

static uint16_t os_key_shortcut(uint16_t keycode, os_variant_t host) {
    // register_code16 skips keymap_config, so profile Ctrl/GUI swaps do not undo this choice.
    uint16_t mod = host == OS_MACOS || host == OS_IOS ? QK_LGUI : QK_LCTL;
    switch (keycode) {
        case OS_ZOOM_OUT:
            return mod | KC_MINUS;
        case OS_ZOOM_IN:
            return mod | KC_EQUAL;
        case OS_UNDO:
            return mod | KC_Z;
        default:
            return host == OS_WINDOWS ? QK_LCTL | KC_Y : mod | QK_LSFT | KC_Z;
    }
}

bool process_record_os_profile(uint16_t keycode, keyrecord_t *record) {
    if (keycode < OS_ZOOM_OUT || keycode > OS_REDO) {
        return true;
    }
    uint16_t *code = &held[keycode - OS_ZOOM_OUT];
    if (record->event.pressed) {
        *code = os_key_shortcut(keycode, detected_host_os());
        register_code16(*code);
    } else if (*code != KC_NO) {
        unregister_code16(*code);
        *code = KC_NO;
    }
    return false;
}

void __real_eeconfig_update_keymap(const keymap_config_t *config);
void __wrap_eeconfig_update_keymap(const keymap_config_t *config) {
    // QMK persists the whole keymap config for changes such as one-shot mode.
    // Magic starts by reloading the persisted config, so its explicit edits are safe.
    if (remapped && config == &keymap_config
#ifdef MAGIC_ENABLE
        && !processing_magic
#endif
    ) {
        keymap_config_t saved;
        eeconfig_read_keymap(&saved);
        keymap_config_t persistent = *config;
        persistent.swap_lctl_lgui = saved.swap_lctl_lgui;
        persistent.swap_rctl_rgui = saved.swap_rctl_rgui;
        __real_eeconfig_update_keymap(&persistent);
    } else {
        __real_eeconfig_update_keymap(config);
    }
}

#ifdef MAGIC_ENABLE
bool __real_process_magic(uint16_t keycode, keyrecord_t *record);
bool __wrap_process_magic(uint16_t keycode, keyrecord_t *record) {
    processing_magic = true;
    bool result = __real_process_magic(keycode, record);
    processing_magic = false;
    if (!result && remapped) {
        set_swap(remap);
    }
    return result;
}
#endif

bool os_profile_via_custom_value(uint8_t *data) {
    bool get = data[0] == WH1TEEND_VIA_GET_CUSTOM;
    bool set = data[0] == WH1TEEND_VIA_SET_CUSTOM;
    switch (data[2]) {
        case WH1TEEND_VIA_OS_PROFILE_INFO:
            if (get) {
                data[3] = WH1TEEND_OS_PROFILE_VERSION;
                data[4] = os;
                data[5] = applied;
                data[6] = 1; // OS shortcut keycodes
                return true;
            }
            break;
        case WH1TEEND_VIA_OS_PROFILE: {
            uint8_t id = data[3];
            if (id >= WH1TEEND_OS_PROFILE_COUNT) {
                break;
            }
            if (get) {
                memcpy(data + 4, &storage.profiles[id], sizeof(os_profile_t));
                return true;
            }
            os_profile_t profile = {data[4], data[5], data[6]};
            if (set && valid_profile(profile)) {
                storage.profiles[id] = profile;
                eeconfig_update_kb_datablock(&profile, BASE + offsetof(os_storage_t, profiles) + id * sizeof(profile), sizeof(profile));
                return true;
            }
            break;
        }
        case WH1TEEND_VIA_OS_PROFILE_REAPPLY:
            if (set && is_keyboard_master()) {
                apply_profile(detected_host_os());
                return true;
            }
            break;
    }
    return false;
}
