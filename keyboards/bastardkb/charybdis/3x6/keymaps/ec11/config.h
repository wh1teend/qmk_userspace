/**
 * Copyright 2022 Charly Delay <charly@codesink.dev> (@0xcharly)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#pragma once

#ifdef VIA_ENABLE
/* VIA configuration. */
#    define DYNAMIC_KEYMAP_LAYER_COUNT 4
#endif // VIA_ENABLE

#ifndef __arm__
/* Disable unused features. */
#    define NO_ACTION_ONESHOT
#endif // __arm__

#ifdef AUTO_MOUSE_DEFAULT_LAYER
#    undef AUTO_MOUSE_DEFAULT_LAYER
#endif
#define AUTO_MOUSE_DEFAULT_LAYER 3

#ifdef LED_DPI_INDICATOR_INDEX
#    undef LED_DPI_INDICATOR_INDEX
#endif
#define LED_DPI_INDICATOR_INDEX 0

#ifdef RGBLIGHT_LED_COUNT
#    undef RGBLIGHT_LED_COUNT
#endif
#define RGBLIGHT_LED_COUNT 41

/* Charybdis-specific features. */

#ifdef POINTING_DEVICE_ENABLE
// Automatically enable the pointer layer when moving the trackball.  See also:
// - `CHARYBDIS_AUTO_POINTER_LAYER_TRIGGER_TIMEOUT_MS`
// - `CHARYBDIS_AUTO_POINTER_LAYER_TRIGGER_THRESHOLD`
// #define CHARYBDIS_AUTO_POINTER_LAYER_TRIGGER_ENABLE
#endif // POINTING_DEVICE_ENABLE

/* Bastardkb/Charybdis-EC11 on the left half. */

// Phases use the trackball SPI pads, which are free on the left half:
// R2 (phase A) -> MOSI, R1 (phase B) -> SCLK. Swap the two pins if the knob
// turns the wrong way.
#define ENCODER_A_PINS {GP23}
#define ENCODER_B_PINS {GP22}
// No encoder on the right half, where GP22/GP23 drive the trackball. NO_PIN
// keeps one unused slot: an empty pin list fails -Warray-bounds.
#define ENCODER_A_PINS_RIGHT {NO_PIN}
#define ENCODER_B_PINS_RIGHT {NO_PIN}
// One event per detent.
#define ENCODER_RESOLUTION 4

// Left LED chain: 18 plate LEDs -> 12 ring LEDs -> 3 thumb LEDs.
#define EC11_RING_FIRST 18
// The custom RGB Matrix driver keeps the strip length the stock driver uses,
// which is longer than the left chain with the ring.
#define WS2812_LED_COUNT RGB_MATRIX_LED_COUNT
