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
// Replies carry it; a sender only streams to a receiver speaking the same version.
#define SPLIT_CLONE_PROTOCOL 2

// CLONE_REPORT returns one receiver field per call, selected by `offset`:
// 0 failure reason, 1 bytes received, 2 bytes programmed, 3 CRC-32 of what was
// programmed, 4 offset of a failed read-back, 5 receiver state.
enum split_clone_op { CLONE_PROBE = 1, CLONE_BEGIN, CLONE_STATUS, CLONE_DATA, CLONE_COMMIT, CLONE_REPORT };
enum split_clone_fail { CLONE_FAIL_NONE, CLONE_FAIL_STATE, CLONE_FAIL_SHORT, CLONE_FAIL_UNPROGRAMMED, CLONE_FAIL_CRC, CLONE_FAIL_READBACK };

// 0 never comes from the handler: a zeroed or stale buffer is not a reply.
// BUSY also answers a request that arrived damaged: the sender repeats it.
enum split_clone_status { CLONE_OK = 1, CLONE_BUSY, CLONE_ERROR };

// QMK's split serial has no payload checksum, and a receiver that pauses
// interrupts for flash work can be left with a request buffer mixing two
// transfers. Each message therefore carries a CRC-32 over its other bytes
// (request: head without `check`, then `len` data bytes). The tag, echoed in
// the reply, keeps a reply left in the shared buffer from passing for a new one.
typedef struct {
    uint8_t  op, tag, len, reserved;
    uint32_t offset; // BEGIN: package size; DATA: package offset; COMMIT: CRC-32
    uint32_t check;
    uint8_t  data[SPLIT_CLONE_DATA_BYTES];
} split_clone_req_t;

typedef struct {
    uint32_t magic;
    uint8_t  op, tag, status, protocol;
    uint32_t value; // PROBE: installed version; STATUS and DATA: bytes received
    uint32_t check;
} split_clone_reply_t;

// Request bytes for a given op: only DATA carries a payload, so probing a half
// with older firmware (smaller RPC buffer) never overflows it.
#define SPLIT_CLONE_REQ_HEAD 12u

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

// Sender state for the host (VIA value WH1TEEND_SPLIT_CLONE_VIA_VALUE; the GET
// request's first value byte selects the page), little-endian.
// Page 0: 0 phase, 1 result, 2 attempts, 3 phase of the last retry, 4 last op,
// 5 last reply status (0xff: no valid reply), 6 own version, 10 other half's
// version, 14 bytes acknowledged, 18 package size, 22 valid replies (u16),
// 24 failed calls (u16).
// Page 1, the receiver at the last retry (0xffffffff: unread): 0 failure reason
// (split_clone_fail), 1 bytes received, 5 bytes programmed, 9 CRC-32 of the
// programmed bytes, 13 CRC-32 the sender expected, 17 failed read-back offset,
// 21 receiver state.
#define SPLIT_CLONE_REPORT_BYTES 26
void split_clone_tx_report(uint8_t page, uint8_t out[SPLIT_CLONE_REPORT_BYTES]);
// Run the sender again from the version probe.
void split_clone_tx_restart(void);

// QMK glue (split_clone.c): register the RPC, then run one step per main-loop pass.
void split_clone_init(void);
void split_clone_task(void);
// VIA GET reports the sender state; SET with 1 restarts it on the USB half.
bool split_clone_via_custom_value(uint8_t *data);
