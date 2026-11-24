// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "keycodes.h"

// QMK's module manifest assigns keycodes dynamically; these are wire-stable.
#define TS_DECADE(prefix) TS_##prefix##0, TS_##prefix##1, TS_##prefix##2, TS_##prefix##3, TS_##prefix##4, TS_##prefix##5, TS_##prefix##6, TS_##prefix##7, TS_##prefix##8, TS_##prefix##9
enum text_slot_keycodes {
    TS_0 = QK_USER_0,
    TS_1, TS_2, TS_3, TS_4, TS_5, TS_6, TS_7, TS_8, TS_9,
    TS_DECADE(1), TS_DECADE(2), TS_DECADE(3), TS_DECADE(4), TS_DECADE(5), TS_DECADE(6), TS_DECADE(7), TS_DECADE(8), TS_DECADE(9),
    TS_DECADE(10), TS_DECADE(11), TS_DECADE(12), TS_DECADE(13), TS_DECADE(14), TS_DECADE(15), TS_DECADE(16), TS_DECADE(17), TS_DECADE(18), TS_DECADE(19),
    TS_DECADE(20), TS_DECADE(21), TS_DECADE(22), TS_DECADE(23), TS_DECADE(24),
    TS_250, TS_251, TS_252, TS_253, TS_254, TS_255,
};
#undef TS_DECADE
