// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// SE_* keycodes would let a host that can remap keys (VIA) unlock Secure, so
// they are disabled; only the physical chord in secure_toggle.c toggles it.
#define SECURE_DISABLE_KEYCODES

// Safety net if the mode is left on: lock after 10 minutes without a key press
// (secure_toggle.c reports key activity; QMK itself does not).
#define SECURE_IDLE_TIMEOUT 600000

// Tells the other half to play the on/off light effect. Slot 30 closes the
// table at 31 entries: the split_clone module pins its RPC there, so without
// that module a fencepost takes it (split_transaction_ids.h gives every entry
// its permanent number).
#ifdef COMMUNITY_MODULE_SPLIT_CLONE_ENABLE
#    define SPLIT_TRANSACTION_IDS_USER RPC_ID_USER_SECURE_FX
#else
#    define SPLIT_TRANSACTION_IDS_USER RPC_ID_USER_SECURE_FX, SPLIT_TRANSACTION_RESERVED_30
#endif
