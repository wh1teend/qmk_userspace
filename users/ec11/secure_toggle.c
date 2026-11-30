// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later

// Holding both outermost top keys (left [0][0] + right [4][0]) toggles QMK
// Secure, which gates VIA's matrix tester. Matrix positions, not keycodes, so a
// host that remaps keys cannot trigger it.
//
// Light feedback on both halves: three white blinks when the mode turns on,
// two seconds of green when it turns off (also after the idle timeout).

#include QMK_KEYBOARD_H
#include "secure.h"
#include "transactions.h"
#ifdef SPLIT_CLONE_ENABLE
#    include "split_clone.h"
#endif

#define TOGGLE_ROW_A 0
#define TOGGLE_COL_A 0
#define TOGGLE_ROW_B 4
#define TOGGLE_COL_B 0

#define BLINK_PHASE_MS 150
#define BLINK_COUNT 3
#define OFF_FX_MS 2000

enum secure_fx { FX_NONE, FX_ON, FX_OFF };

static uint8_t  fx         = FX_NONE;
static uint32_t fx_started = 0;
// Effect still to be sent to the other half, FX_NONE when nothing is queued.
static uint8_t fx_to_send = FX_NONE;

static void fx_start(uint8_t kind) {
    fx         = kind;
    fx_started = timer_read32();
}

static void fx_rpc_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == 1) fx_start(*(const uint8_t *)in_data);
}

void keyboard_post_init_user(void) {
    transaction_register_rpc(RPC_ID_USER_SECURE_FX, fx_rpc_handler);
#ifdef SPLIT_CLONE_ENABLE
    split_clone_init();
#endif
}

bool secure_hook_user(secure_status_t status) {
    static secure_status_t last = SECURE_LOCKED;
    if (status != last && status != SECURE_PENDING) {
        fx_start(status == SECURE_UNLOCKED ? FX_ON : FX_OFF);
        fx_to_send = fx;
    }
    last = status;
    return true;
}

void housekeeping_task_user(void) {
    // Sent from the main loop rather than from inside key processing.
    if (fx_to_send != FX_NONE && is_keyboard_master() && transaction_rpc_send(RPC_ID_USER_SECURE_FX, 1, &fx_to_send)) {
        fx_to_send = FX_NONE;
    }
#ifdef SPLIT_CLONE_ENABLE
    split_clone_task();
#endif
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    // Set when the chord toggles; cleared when either chord key is released.
    // Both presses can come from one matrix scan (the matrix is updated before
    // either event is processed), so without it the second press would toggle
    // back.
    static bool    latched = false;
    const keypos_t key     = record->event.key;
    const bool     on_a    = key.row == TOGGLE_ROW_A && key.col == TOGGLE_COL_A;
    const bool     on_b    = key.row == TOGGLE_ROW_B && key.col == TOGGLE_COL_B;
    if (!record->event.pressed) {
        if (on_a || on_b) latched = false;
        return true;
    }
    secure_activity_event();
    if ((on_a && matrix_is_on(TOGGLE_ROW_B, TOGGLE_COL_B)) || (on_b && matrix_is_on(TOGGLE_ROW_A, TOGGLE_COL_A))) {
        if (!latched) {
            latched = true;
            secure_is_unlocked() ? secure_lock() : secure_unlock();
        }
        // Chord presses are swallowed.
        return false;
    }
    return true;
}

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    if (fx == FX_NONE) return false;
    const uint32_t elapsed = timer_elapsed32(fx_started);
    hsv_t          hsv     = {0, 0, rgb_matrix_get_val()};
    if (fx == FX_ON) {
        if (elapsed >= 2 * BLINK_COUNT * BLINK_PHASE_MS) {
            fx = FX_NONE;
            return false;
        }
        if ((elapsed / BLINK_PHASE_MS) % 2) hsv.v = 0; // off phase of the blink
    } else {
        if (elapsed >= OFF_FX_MS) {
            fx = FX_NONE;
            return false;
        }
        hsv.h = 85; // green
        hsv.s = 255;
    }
    const rgb_t rgb = hsv_to_rgb(hsv);
    for (uint8_t i = led_min; i < led_max; i++) {
        rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
    }
    return false;
}
