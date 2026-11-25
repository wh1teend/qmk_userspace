# Shared by the charybdis/{3x6,3x5} `ec11` keymaps (QMK picks users/<keymap>/).

# VIA's matrix tester only reports key presses while QMK Secure is unlocked
# (quantum/via.c, id_switch_matrix_state). secure_toggle.c switches it from a
# physical key chord.
SECURE_ENABLE = yes
SRC += secure_toggle.c

# VIA custom value 0x80 reboots into the RP2040 ROM bootloader (modules/wh1teend/via_custom_values.c).
OPT_DEFS += -DWH1TEEND_BOOTSEL_VIA_ENABLE
DEFERRED_EXEC_ENABLE = yes
