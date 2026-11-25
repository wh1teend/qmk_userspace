// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Split clone: after an update over USB, the USB half streams its installed
// signed package (header + image, exactly as bkboot stored it) to the other
// half over the split link. That half stages it in flash and reboots into
// bkboot, which verifies signature, board and rollback floor before
// installing, exactly as for a USB update. Nothing here can install firmware
// bkboot would reject.
//
// The core below is platform-free; split_clone.c supplies the QMK glue.

#include <stdbool.h>
#include <stdint.h>

#define SPLIT_CLONE_DATA_BYTES 128
#define SPLIT_CLONE_MAGIC 0x4C434B42u // "BKCL"

enum split_clone_op { CLONE_PROBE = 1, CLONE_BEGIN, CLONE_STATUS, CLONE_DATA, CLONE_COMMIT };

// 0 never comes from the handler: a zeroed or stale buffer is not a reply.
enum split_clone_status { CLONE_OK = 1, CLONE_BUSY, CLONE_ERROR };

// The request carries a tag the reply must echo, so a reply left in the
// shared buffer by an earlier request is never taken for this one.
typedef struct {
    uint8_t  op, tag, len, reserved;
    uint32_t offset; // BEGIN: package size; DATA: package offset; COMMIT: CRC-32
    uint8_t  data[SPLIT_CLONE_DATA_BYTES];
} split_clone_req_t;

typedef struct {
    uint32_t magic;
    uint8_t  op, tag, status, reserved;
    uint32_t value; // PROBE: installed version; STATUS and DATA: bytes received
} split_clone_reply_t;

// Request bytes for a given op: only DATA carries a payload, so probing a half
// with older firmware (smaller RPC buffer) never overflows it.
#define SPLIT_CLONE_REQ_HEAD 8u

// Platform, implemented by split_clone.c (and by the host test).
const uint8_t *clone_flash(void); // whole flash, XIP-mapped
void           clone_flash_erase(uint32_t offset);
void           clone_flash_program(uint32_t offset, const uint8_t page[256]);
uint32_t       clone_now_ms(void);
bool           clone_rpc(const split_clone_req_t *req, uint8_t req_len, split_clone_reply_t *reply);
void           clone_reboot_staged(void);
void           clone_lock(void);
void           clone_unlock(void);

// Other half (receiver): RPC handler and main-loop step.
void split_clone_rx_handle(const split_clone_req_t *req, uint8_t req_len, split_clone_reply_t *reply);
void split_clone_rx_task(void);

// USB half (sender): call once per main-loop pass.
enum split_clone_result { CLONE_RUNNING, CLONE_NOT_NEEDED, CLONE_DONE, CLONE_FAILED };
enum split_clone_result split_clone_tx_task(void);
uint32_t                split_clone_installed_version(void);

// QMK glue (split_clone.c): register the RPC, then run one step per main-loop pass.
void split_clone_init(void);
void split_clone_task(void);
