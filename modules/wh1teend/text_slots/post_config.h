// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#if !defined(EECONFIG_USER_DATA_SIZE) || EECONFIG_USER_DATA_SIZE < 4096
#    undef EECONFIG_USER_DATA_SIZE
#    define EECONFIG_USER_DATA_SIZE 4096
#endif
