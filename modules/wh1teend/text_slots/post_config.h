// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "../firmware_limits.h"

#if defined(COMMUNITY_MODULE_ARGOS_ENABLE)
#    ifdef EECONFIG_USER_DATA_SIZE
#        error "Text Slots requires exclusive use of the user datablock"
#    endif
// Argos starts at the max address itself; keep the final logical byte reserved.
#    define EECONFIG_USER_DATA_SIZE (WEAR_LEVELING_LOGICAL_SIZE - 1 - ARGOS_EEPROM_SIZE_CALC - WH1TEEND_EEPROM_HEADROOM - WH1TEEND_QMK_CORE_SIZE - WH1TEEND_KB_DATA_BYTES - WH1TEEND_VIA_CONFIG_SIZE - WH1TEEND_VIA_MAP_BYTES - DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE)
#elif !defined(EECONFIG_USER_DATA_SIZE) || EECONFIG_USER_DATA_SIZE < 24576
#    undef EECONFIG_USER_DATA_SIZE
#    define EECONFIG_USER_DATA_SIZE 24576
#endif
