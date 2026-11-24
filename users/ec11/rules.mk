# Shared by the charybdis/{3x6,3x5} `ec11` keymaps (QMK picks users/<keymap>/).

# VIA's matrix tester only reports key presses while QMK Secure is unlocked
# (quantum/via.c, id_switch_matrix_state). secure_toggle.c switches it from a
# physical key chord.
SECURE_ENABLE = yes
SRC += secure_toggle.c

# The RP2040 bootloader source defines a strong ROM reset routine. Select
# QMK's custom hooks instead, and emit only the signed updater's app payload.
BOOTLOADER = custom
MCU_LDSCRIPT = RP2040_BKBOOT_APP
override LDSCRIPT := $(USER_PATH)/$(MCU_LDSCRIPT).ld
LDFLAGS += -L$(TOP_DIR)/platforms/chibios/boards/common/ld
FIRMWARE_FORMAT = bin
SRC += bkboot.c
OPT_DEFS += -DBKBOOT_ENABLE
DEFERRED_EXEC_ENABLE = yes
