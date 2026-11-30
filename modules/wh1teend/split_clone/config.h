// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// The split RPC that carries split clone. A userspace that fixes transaction
// numbers may redefine this to add its own entries after it.
#define SPLIT_TRANSACTION_IDS_MODULE_SPLIT_CLONE RPC_ID_SPLIT_CLONE

// One DATA request (12-byte head + 128 bytes). Probes stay small, so a half
// with the default 32-byte buffer is never overrun.
#ifndef RPC_M2S_BUFFER_SIZE
#    define RPC_M2S_BUFFER_SIZE 140
#endif
