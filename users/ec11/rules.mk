# Shared by the charybdis/{3x6,3x5} `ec11` keymaps (QMK picks users/<keymap>/).

# VIA's matrix tester only reports key presses while QMK Secure is unlocked
# (quantum/via.c, id_switch_matrix_state). secure_toggle.c switches it from a
# physical key chord.
SECURE_ENABLE = yes
SRC += secure_toggle.c
# QMK's split RPC target trusts lengths and ids from the TRRS link; validate them.
SRC += split_rpc_guard.c

# Plain RP2040 UF2 firmware: QK_BOOT, Bootmagic and the VIA reboot all enter the
# boot ROM drive. Split clone then copies this half's image to the other half.
SRC += split_clone.c split_clone_core.c
OPT_DEFS += -DSPLIT_CLONE_ENABLE -DWH1TEEND_BOOTSEL_VIA_ENABLE
DEFERRED_EXEC_ENABLE = yes
