// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// SE_* keycodes would let a host that can remap keys (VIA) unlock Secure, so
// they are disabled; only the physical chord in secure_toggle.c toggles it.
#define SECURE_DISABLE_KEYCODES

// Safety net if the mode is left on: lock after 10 minutes without a key press
// (secure_toggle.c reports key activity; QMK itself does not).
#define SECURE_IDLE_TIMEOUT 600000

// Tells the other half to play the on/off light effect; split clone streams
// the signed package to the other half (split_clone.h). The fencepost pins the
// table size; split_transaction_ids.h gives every entry its permanent number.
#define SPLIT_TRANSACTION_IDS_USER RPC_ID_USER_SECURE_FX, RPC_ID_USER_SPLIT_CLONE, SPLIT_TRANSACTION_RESERVED_30
// One split clone DATA request (12-byte head + 128 bytes). Probes stay small,
// so a half with the default 32-byte buffer is never overrun.
#define RPC_M2S_BUFFER_SIZE 140
