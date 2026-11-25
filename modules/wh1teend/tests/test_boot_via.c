// SPDX-License-Identifier: GPL-2.0-or-later
// VIA custom value 0x80: capability probe and the guarded reboot into the ROM bootloader.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define RAW_EPSIZE 32
#define WH1TEEND_BOOTSEL_VIA_ENABLE

enum { id_custom_set_value = 0x07, id_custom_get_value = 0x08, id_custom_channel = 0, id_unhandled = 0xff };

typedef uint8_t deferred_token;
typedef uint32_t (*deferred_exec_callback)(uint32_t trigger_time, void *cb_arg);
#define INVALID_DEFERRED_TOKEN 0

static unsigned               scheduled, jumps;
static uint32_t               scheduled_delay;
static deferred_exec_callback scheduled_callback;
static bool                   defer_fails;

static deferred_token defer_exec(uint32_t delay_ms, deferred_exec_callback callback, void *cb_arg) {
    (void)cb_arg;
    if (defer_fails) {
        return INVALID_DEFERRED_TOKEN;
    }
    ++scheduled;
    scheduled_delay    = delay_ms;
    scheduled_callback = callback;
    return 1;
}

static void bootloader_jump(void) {
    ++jumps;
}

#include "../via_custom_values.c"

static void run(const uint8_t request[32], uint8_t length, uint8_t reply[32]) {
    memcpy(reply, request, 32);
    via_custom_value_command_kb(reply, length);
}

int main(void) {
    uint8_t reply[32];

    // The probe reports ROM BOOTSEL, not bkboot, and leaves the rest of the report alone.
    const uint8_t get[32] = {0x08, 0, 0x80, [31] = 0xac};
    run(get, 32, reply);
    const uint8_t want_get[32] = {0x08, 0, 0x80, 'R', 'O', 'M', 1, [31] = 0xac};
    assert(memcmp(reply, want_get, 32) == 0 && scheduled == 0);

    // Wrong confirm byte, a short report, and other channels never schedule a reboot.
    const uint8_t wrong_byte[32] = {0x07, 0, 0x80, 2};
    run(wrong_byte, 32, reply);
    assert(reply[0] == 0xff && scheduled == 0);
    const uint8_t enter[32] = {0x07, 0, 0x80, 1};
    run(enter, 31, reply);
    assert(reply[0] == 0xff && scheduled == 0);
    const uint8_t other_channel[32] = {0x07, 3, 0x80, 1};
    run(other_channel, 32, reply);
    assert(reply[0] == 0xff && scheduled == 0);

    // A failed schedule reports unhandled instead of claiming success.
    defer_fails = true;
    run(enter, 32, reply);
    assert(reply[0] == 0xff && scheduled == 0);
    defer_fails = false;

    // The confirmed request is echoed now; the jump happens only when the deferred callback runs.
    run(enter, 32, reply);
    assert(memcmp(reply, enter, 32) == 0 && scheduled == 1 && jumps == 0);
    assert(scheduled_delay == WH1TEEND_BKBOOT_VIA_DELAY_MS && scheduled_callback);
    assert(scheduled_callback(0, NULL) == 0 && jumps == 1);
    return 0;
}
