VIA_ENABLE = yes

# Bastardkb/Charybdis-EC11 on the left half. The push switch is a plain matrix
# key (the innermost thumb, [3,1]), so only rotation needs firmware support.
ENCODER_ENABLE = yes
ENCODER_MAP_ENABLE = yes

# The 12 ring LEDs sit in the left chain between the plate and the thumb
# cluster. ec11_led_ring.c replaces the stock RGB Matrix driver and still
# drives the strip through the regular WS2812 driver.
RGB_MATRIX_DRIVER = custom
WS2812_DRIVER_REQUIRED = yes
SRC += ec11_led_ring.c
