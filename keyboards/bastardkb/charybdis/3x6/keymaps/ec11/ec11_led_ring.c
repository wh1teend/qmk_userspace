// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later

// RGB Matrix driver for a left half whose LED chain has a
// Bastardkb/Charybdis-EC11 board spliced in before the thumb cluster:
//
//   plate LEDs -> 12 ring LEDs -> 3 thumb LEDs
//
// g_led_config does not know the ring exists, so the logical LED indices stay
// as they are and only the physical ones move: the thumb LEDs shift past the
// ring, and the whole ring mirrors one thumb LED. Every write to that LED
// (effects, indicators, switching the matrix off) reaches the ring too.

#include "quantum.h"
#include "ws2812.h"

#ifndef EC11_RING_FIRST
#    error "EC11_RING_FIRST (number of plate LEDs before the ring) must be set in config.h"
#endif

#define EC11_RING_COUNT 12
#define EC11_THUMB_COUNT 3

// Logical LED the ring copies: the innermost thumb key (matrix [3][1], LED 20),
// the position the encoder switch is wired to.
#define EC11_RING_SOURCE (EC11_RING_FIRST + 2)

_Static_assert(EC11_RING_FIRST + EC11_RING_COUNT + EC11_THUMB_COUNT <= WS2812_LED_COUNT, "LED chain with the EC11 ring does not fit in WS2812_LED_COUNT");

// `index` is already local to this half (see rgb_matrix_led_index).
static void ec11_set_color(int index, uint8_t red, uint8_t green, uint8_t blue) {
    if (!is_keyboard_left() || index < EC11_RING_FIRST) {
        ws2812_set_color(index, red, green, blue);
        return;
    }

    ws2812_set_color(index + EC11_RING_COUNT, red, green, blue);

    if (index == EC11_RING_SOURCE) {
        for (uint8_t i = 0; i < EC11_RING_COUNT; i++) {
            ws2812_set_color(EC11_RING_FIRST + i, red, green, blue);
        }
    }
}

const rgb_matrix_driver_t rgb_matrix_driver = {
    .init          = ws2812_init,
    .flush         = ws2812_flush,
    .set_color     = ec11_set_color,
    .set_color_all = ws2812_set_color_all,
};
