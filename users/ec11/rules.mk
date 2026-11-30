# Shared by the charybdis/{3x6,3x5} `ec11` keymaps (QMK picks users/<keymap>/).

# VIA's matrix tester only reports key presses while QMK Secure is unlocked
# (quantum/via.c, id_switch_matrix_state). secure_toggle.c switches it from a
# physical key chord.
SECURE_ENABLE = yes
SRC += secure_toggle.c
# The VIA reboot request waits for its reply to leave before the jump (via_custom_values.c).
DEFERRED_EXEC_ENABLE = yes
