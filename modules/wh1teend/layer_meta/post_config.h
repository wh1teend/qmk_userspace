// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "../firmware_limits.h"

#ifdef EECONFIG_KB_DATA_SIZE
#    error "Layer Metadata requires exclusive use of the keyboard datablock"
#endif

// eeconfig.h needs the size before dynamic_keymap.h supplies its default.
#ifndef DYNAMIC_KEYMAP_LAYER_COUNT
#    define DYNAMIC_KEYMAP_LAYER_COUNT 4
#endif

#define EECONFIG_KB_DATA_SIZE (4 + DYNAMIC_KEYMAP_LAYER_COUNT * (1 + WH1TEEND_LAYER_NAME_MAX))
