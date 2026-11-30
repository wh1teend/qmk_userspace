// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "keycodes.h"

// Wire-stable, right after the 256 text slot keycodes; os_profile.c checks the protocol base.
enum os_key_keycodes {
    OS_ZOOM_OUT = QK_USER + 256,
    OS_ZOOM_IN,
    OS_UNDO,
    OS_REDO,
};
