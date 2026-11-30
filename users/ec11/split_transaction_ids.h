// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

/*
 * Fixed split transaction IDs. Adapted from Quentin LEBASTARD's
 * modules/bastardkb/argos/split_transaction_ids.h in
 * https://github.com/bstiq/qmk_userspace_bstiq: IDs 0-20 match his table,
 * 21-22 are this userspace's RPCs, and his 25 (split flash) stays unused here.
 *
 * QMK numbers split transactions by their position in an enum whose entries
 * depend on enabled features, so toggling a split feature used to renumber
 * every later transaction and the halves stopped understanding each other,
 * split clone included. post_config.h is force-included before any source, so
 * QMK's enum is included here with each entry temporarily rewritten as an
 * explicit assignment, instead of copying the enum and drifting from upstream.
 * Features now only decide whether a transaction exists, never its number.
 *
 * This still does not make mixed builds interoperate: a transaction only one
 * half knows is acknowledged by the other with no payload. And changing to
 * this table renumbers the link once, so both halves must be flashed over USB
 * once before split clone works again.
 */
#if defined(SPLIT_KEYBOARD) && !defined(__ASSEMBLER__)

/* Reject entries for which this table has no permanent assignment. */
#    if defined(USE_I2C)
#        error "Fixed split IDs: I2C_EXECUTE_CALLBACK needs an explicit permanent ID"
#    endif
#    if defined(BACKLIGHT_ENABLE)
#        error "Fixed split IDs: PUT_BACKLIGHT needs an explicit permanent ID"
#    endif
#    if defined(RGBLIGHT_ENABLE) && defined(RGBLIGHT_SPLIT)
#        error "Fixed split IDs: PUT_RGBLIGHT needs an explicit permanent ID"
#    endif
#    if defined(LED_MATRIX_ENABLE) && defined(LED_MATRIX_SPLIT)
#        error "Fixed split IDs: PUT_LED_MATRIX needs an explicit permanent ID"
#    endif
#    if defined(WPM_ENABLE) && defined(SPLIT_WPM_ENABLE)
#        error "Fixed split IDs: PUT_WPM needs an explicit permanent ID"
#    endif
#    if defined(OLED_ENABLE) && defined(SPLIT_OLED_ENABLE)
#        error "Fixed split IDs: PUT_OLED needs an explicit permanent ID"
#    endif
#    if defined(ST7565_ENABLE) && defined(SPLIT_ST7565_ENABLE)
#        error "Fixed split IDs: PUT_ST7565 needs an explicit permanent ID"
#    endif
#    if defined(DIGITIZER_ENABLE) && defined(SPLIT_DIGITIZER_ENABLE)
#        error "Fixed split IDs: split digitizer transactions need explicit permanent IDs"
#    endif
#    if defined(SPLIT_WATCHDOG_ENABLE)
#        error "Fixed split IDs: PUT_WATCHDOG needs an explicit permanent ID"
#    endif
#    if defined(HAPTIC_ENABLE) && defined(SPLIT_HAPTIC_ENABLE)
#        error "Fixed split IDs: PUT_HAPTIC needs an explicit permanent ID"
#    endif
#    if defined(SPLIT_ACTIVITY_ENABLE)
#        error "Fixed split IDs: PUT_ACTIVITY needs an explicit permanent ID"
#    endif
#    if defined(OS_DETECTION_ENABLE) && defined(SPLIT_DETECTED_OS_ENABLE)
#        error "Fixed split IDs: PUT_DETECTED_OS needs an explicit permanent ID"
#    endif
#    if defined(SPLIT_TRANSACTION_IDS_MODULE_BK_POINTING_DEVICE) || defined(SPLIT_TRANSACTION_IDS_MODULE_ARGOS) || defined(SPLIT_TRANSACTION_IDS_MODULE_TEXT_SLOTS) || defined(SPLIT_TRANSACTION_IDS_MODULE_LAYER_META) || defined(SPLIT_TRANSACTION_IDS_MODULE_TAP_HOLD) || defined(SPLIT_TRANSACTION_IDS_MODULE_OS_PROFILE)
#        error "Fixed split IDs: community module transactions need explicit permanent IDs"
#    endif
/* Modules come after _USER, so the fencepost must follow split clone's RPC, the
   only module transaction. Its module config.h defines the bare entry. */
#    if !defined(COMMUNITY_MODULE_SPLIT_CLONE_ENABLE)
#        error "Fixed split IDs: the split_clone module carries the table's fencepost"
#    endif
#    undef SPLIT_TRANSACTION_IDS_MODULE_SPLIT_CLONE
#    define SPLIT_TRANSACTION_IDS_MODULE_SPLIT_CLONE RPC_ID_SPLIT_CLONE, SPLIT_TRANSACTION_RESERVED_30

/* Permanent values. */
#    define BK_TID_GET_SLAVE_MATRIX_CHECKSUM 0
#    define BK_TID_GET_SLAVE_MATRIX_DATA 1
#    define BK_TID_PUT_MASTER_MATRIX 2
#    define BK_TID_GET_ENCODERS_CHECKSUM 3
#    define BK_TID_GET_ENCODERS_DATA 4
#    define BK_TID_CMD_ENCODER_DRAIN 5
#    define BK_TID_PUT_SYNC_TIMER 6
#    define BK_TID_PUT_LAYER_STATE 7
#    define BK_TID_PUT_DEFAULT_LAYER_STATE 8
#    define BK_TID_PUT_LED_STATE 9
#    define BK_TID_PUT_MODS 10
#    define BK_TID_PUT_RGB_MATRIX 11
#    define BK_TID_GET_POINTING_CHECKSUM 12
#    define BK_TID_GET_POINTING_DATA 13
#    define BK_TID_PUT_POINTING_CPI 14
#    define BK_TID_PUT_RPC_INFO 15
#    define BK_TID_PUT_RPC_REQ_DATA 16
#    define BK_TID_EXECUTE_RPC 17
#    define BK_TID_GET_RPC_RESP_DATA 18
#    define BK_TID_RPC_ID_RGB_SYNC 19
#    define BK_TID_RPC_ID_LED_MATRIX_SYNC 20
#    define BK_TID_RPC_ID_USER_SECURE_FX 21
#    define BK_TID_RPC_ID_SPLIT_CLONE 22
/* 23-29 are reserved; 30 is a fencepost that fixes NUM_TOTAL_TRANSACTIONS at 31. */
#    define BK_TID_RESERVED_30 30
#    define BK_TID_NUM_TOTAL_TRANSACTIONS 31

#    define GET_SLAVE_MATRIX_CHECKSUM GET_SLAVE_MATRIX_CHECKSUM = BK_TID_GET_SLAVE_MATRIX_CHECKSUM
#    define GET_SLAVE_MATRIX_DATA GET_SLAVE_MATRIX_DATA = BK_TID_GET_SLAVE_MATRIX_DATA
#    define PUT_MASTER_MATRIX PUT_MASTER_MATRIX = BK_TID_PUT_MASTER_MATRIX
#    define GET_ENCODERS_CHECKSUM GET_ENCODERS_CHECKSUM = BK_TID_GET_ENCODERS_CHECKSUM
#    define GET_ENCODERS_DATA GET_ENCODERS_DATA = BK_TID_GET_ENCODERS_DATA
#    define CMD_ENCODER_DRAIN CMD_ENCODER_DRAIN = BK_TID_CMD_ENCODER_DRAIN
#    define PUT_SYNC_TIMER PUT_SYNC_TIMER = BK_TID_PUT_SYNC_TIMER
#    define PUT_LAYER_STATE PUT_LAYER_STATE = BK_TID_PUT_LAYER_STATE
#    define PUT_DEFAULT_LAYER_STATE PUT_DEFAULT_LAYER_STATE = BK_TID_PUT_DEFAULT_LAYER_STATE
#    define PUT_LED_STATE PUT_LED_STATE = BK_TID_PUT_LED_STATE
#    define PUT_MODS PUT_MODS = BK_TID_PUT_MODS
#    define PUT_RGB_MATRIX PUT_RGB_MATRIX = BK_TID_PUT_RGB_MATRIX
#    define GET_POINTING_CHECKSUM GET_POINTING_CHECKSUM = BK_TID_GET_POINTING_CHECKSUM
#    define GET_POINTING_DATA GET_POINTING_DATA = BK_TID_GET_POINTING_DATA
#    define PUT_POINTING_CPI PUT_POINTING_CPI = BK_TID_PUT_POINTING_CPI
#    define PUT_RPC_INFO PUT_RPC_INFO = BK_TID_PUT_RPC_INFO
#    define PUT_RPC_REQ_DATA PUT_RPC_REQ_DATA = BK_TID_PUT_RPC_REQ_DATA
#    define EXECUTE_RPC EXECUTE_RPC = BK_TID_EXECUTE_RPC
#    define GET_RPC_RESP_DATA GET_RPC_RESP_DATA = BK_TID_GET_RPC_RESP_DATA
#    define RPC_ID_RGB_SYNC RPC_ID_RGB_SYNC = BK_TID_RPC_ID_RGB_SYNC
#    define RPC_ID_LED_MATRIX_SYNC RPC_ID_LED_MATRIX_SYNC = BK_TID_RPC_ID_LED_MATRIX_SYNC
#    define RPC_ID_USER_SECURE_FX RPC_ID_USER_SECURE_FX = BK_TID_RPC_ID_USER_SECURE_FX
#    define RPC_ID_SPLIT_CLONE RPC_ID_SPLIT_CLONE = BK_TID_RPC_ID_SPLIT_CLONE
#    define SPLIT_TRANSACTION_RESERVED_30 SPLIT_TRANSACTION_RESERVED_30 = BK_TID_RESERVED_30

/* NUM_TOTAL_TRANSACTIONS follows the last entry (the fencepost) and is asserted below. */
#    include "transaction_id_define.h"

/* Keep the enum-rewriting macros out of ordinary source. */
#    undef GET_SLAVE_MATRIX_CHECKSUM
#    undef GET_SLAVE_MATRIX_DATA
#    undef PUT_MASTER_MATRIX
#    undef GET_ENCODERS_CHECKSUM
#    undef GET_ENCODERS_DATA
#    undef CMD_ENCODER_DRAIN
#    undef PUT_SYNC_TIMER
#    undef PUT_LAYER_STATE
#    undef PUT_DEFAULT_LAYER_STATE
#    undef PUT_LED_STATE
#    undef PUT_MODS
#    undef PUT_RGB_MATRIX
#    undef GET_POINTING_CHECKSUM
#    undef GET_POINTING_DATA
#    undef PUT_POINTING_CPI
#    undef PUT_RPC_INFO
#    undef PUT_RPC_REQ_DATA
#    undef EXECUTE_RPC
#    undef GET_RPC_RESP_DATA
#    undef RPC_ID_RGB_SYNC
#    undef RPC_ID_LED_MATRIX_SYNC
#    undef RPC_ID_USER_SECURE_FX
#    undef RPC_ID_SPLIT_CLONE
#    undef SPLIT_TRANSACTION_RESERVED_30

/* The sum equals the union only when every pinned value occurs exactly once. */
#    define BK_TID_MASK ((1ULL << BK_TID_GET_SLAVE_MATRIX_CHECKSUM) | (1ULL << BK_TID_GET_SLAVE_MATRIX_DATA) | (1ULL << BK_TID_PUT_MASTER_MATRIX) | (1ULL << BK_TID_GET_ENCODERS_CHECKSUM) | (1ULL << BK_TID_GET_ENCODERS_DATA) | (1ULL << BK_TID_CMD_ENCODER_DRAIN) | (1ULL << BK_TID_PUT_SYNC_TIMER) | (1ULL << BK_TID_PUT_LAYER_STATE) | (1ULL << BK_TID_PUT_DEFAULT_LAYER_STATE) | (1ULL << BK_TID_PUT_LED_STATE) | (1ULL << BK_TID_PUT_MODS) | (1ULL << BK_TID_PUT_RGB_MATRIX) | (1ULL << BK_TID_GET_POINTING_CHECKSUM) | (1ULL << BK_TID_GET_POINTING_DATA) | (1ULL << BK_TID_PUT_POINTING_CPI) | (1ULL << BK_TID_PUT_RPC_INFO) | (1ULL << BK_TID_PUT_RPC_REQ_DATA) | (1ULL << BK_TID_EXECUTE_RPC) | (1ULL << BK_TID_GET_RPC_RESP_DATA) | (1ULL << BK_TID_RPC_ID_RGB_SYNC) | (1ULL << BK_TID_RPC_ID_LED_MATRIX_SYNC) | (1ULL << BK_TID_RPC_ID_USER_SECURE_FX) | (1ULL << BK_TID_RPC_ID_SPLIT_CLONE) | (1ULL << BK_TID_RESERVED_30))
#    define BK_TID_SUM ((1ULL << BK_TID_GET_SLAVE_MATRIX_CHECKSUM) + (1ULL << BK_TID_GET_SLAVE_MATRIX_DATA) + (1ULL << BK_TID_PUT_MASTER_MATRIX) + (1ULL << BK_TID_GET_ENCODERS_CHECKSUM) + (1ULL << BK_TID_GET_ENCODERS_DATA) + (1ULL << BK_TID_CMD_ENCODER_DRAIN) + (1ULL << BK_TID_PUT_SYNC_TIMER) + (1ULL << BK_TID_PUT_LAYER_STATE) + (1ULL << BK_TID_PUT_DEFAULT_LAYER_STATE) + (1ULL << BK_TID_PUT_LED_STATE) + (1ULL << BK_TID_PUT_MODS) + (1ULL << BK_TID_PUT_RGB_MATRIX) + (1ULL << BK_TID_GET_POINTING_CHECKSUM) + (1ULL << BK_TID_GET_POINTING_DATA) + (1ULL << BK_TID_PUT_POINTING_CPI) + (1ULL << BK_TID_PUT_RPC_INFO) + (1ULL << BK_TID_PUT_RPC_REQ_DATA) + (1ULL << BK_TID_EXECUTE_RPC) + (1ULL << BK_TID_GET_RPC_RESP_DATA) + (1ULL << BK_TID_RPC_ID_RGB_SYNC) + (1ULL << BK_TID_RPC_ID_LED_MATRIX_SYNC) + (1ULL << BK_TID_RPC_ID_USER_SECURE_FX) + (1ULL << BK_TID_RPC_ID_SPLIT_CLONE) + (1ULL << BK_TID_RESERVED_30))

STATIC_ASSERT(RPC_ID_SPLIT_CLONE == 22, "Split clone must remain transaction 22");
STATIC_ASSERT(SPLIT_TRANSACTION_RESERVED_30 == 30, "The split table fencepost must remain at transaction 30");
STATIC_ASSERT(NUM_TOTAL_TRANSACTIONS == BK_TID_NUM_TOTAL_TRANSACTIONS, "The split protocol must keep 31 slots");
STATIC_ASSERT(BK_TID_SUM == BK_TID_MASK, "Duplicate pinned split transaction IDs");
STATIC_ASSERT((BK_TID_MASK >> NUM_TOTAL_TRANSACTIONS) == 0, "A pinned split transaction ID is outside the transaction table");
STATIC_ASSERT(GET_RPC_RESP_DATA < RPC_ID_RGB_SYNC, "Core RPC entries collide with Argos RPC IDs");

#endif
