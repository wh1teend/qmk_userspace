// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later

// QMK side of split clone (see split_clone.h).

#include <string.h>
#include QMK_KEYBOARD_H
#include "bootloader.h"
#include "transactions.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/structs/watchdog.h"
#include "split_clone.h"
#include "../../modules/wh1teend/common/protocol_generated.h"

_Static_assert(RPC_M2S_BUFFER_SIZE >= sizeof(split_clone_req_t), "a DATA request fits the RPC buffer");
_Static_assert(RPC_S2M_BUFFER_SIZE >= sizeof(split_clone_reply_t), "a reply fits the RPC buffer");

static uint32_t irq_state;

const uint8_t *clone_flash(void) {
    return (const uint8_t *)WH1TEEND_BKBOOT_FLASH_BASE;
}

void clone_lock(void) {
    irq_state = save_and_disable_interrupts();
}

void clone_unlock(void) {
    restore_interrupts(irq_state);
}

static bool in_staging(uint32_t offset, uint32_t len) {
    return offset >= WH1TEEND_BKBOOT_STAGING_OFFSET && offset + len <= WH1TEEND_BKBOOT_STAGING_OFFSET + WH1TEEND_BKBOOT_STAGING_BYTES;
}

// Called with clone_lock() held: interrupts stay off while XIP is unavailable.
void clone_flash_erase(uint32_t offset) {
    if (in_staging(offset, WH1TEEND_BKBOOT_SECTOR_BYTES)) flash_range_erase(offset, WH1TEEND_BKBOOT_SECTOR_BYTES);
}

void clone_flash_program(uint32_t offset, const uint8_t page[256]) {
    if (in_staging(offset, WH1TEEND_BKBOOT_PAGE_BYTES)) flash_range_program(offset, page, WH1TEEND_BKBOOT_PAGE_BYTES);
}

uint32_t clone_now_ms(void) {
    return timer_read32();
}

bool clone_rpc(const split_clone_req_t *req, uint8_t req_len, split_clone_reply_t *reply) {
    return transaction_rpc_exec(RPC_ID_USER_SPLIT_CLONE, req_len, req, sizeof *reply, reply);
}

void clone_reboot_staged(void) {
    watchdog_hw->scratch[0] = WH1TEEND_BKBOOT_STAGED_MAGIC;
    mcu_reset();
}

static void rpc_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    // The shared RPC buffers are byte arrays: copy through aligned locals.
    split_clone_req_t   req = {0};
    split_clone_reply_t reply;
    if (out_len < sizeof reply) return;
    memcpy(&req, in_data, in_len < sizeof req ? in_len : sizeof req);
    split_clone_rx_handle(&req, in_len, &reply);
    memcpy(out_data, &reply, sizeof reply);
}

void split_clone_init(void) {
    transaction_register_rpc(RPC_ID_USER_SPLIT_CLONE, rpc_handler);
}

void split_clone_task(void) {
    if (is_keyboard_master()) {
        split_clone_tx_task();
    } else {
        split_clone_rx_task();
    }
}

bool split_clone_via_custom_value(uint8_t *data) {
    if (data[2] != WH1TEEND_SPLIT_CLONE_VIA_VALUE) return false;
    if (data[0] == WH1TEEND_VIA_GET_CUSTOM) {
        split_clone_tx_report(data[3], data + 3);
    } else if (data[0] == WH1TEEND_VIA_SET_CUSTOM && data[3] == 1 && is_keyboard_master()) {
        split_clone_tx_restart();
    } else {
        data[0] = WH1TEEND_VIA_UNHANDLED;
    }
    return true;
}
