# Shared by the charybdis/{3x6,3x5} `ec11` keymaps (QMK picks users/<keymap>/).

# VIA's matrix tester only reports key presses while QMK Secure is unlocked
# (quantum/via.c, id_switch_matrix_state). secure_toggle.c switches it from a
# physical key chord.
SECURE_ENABLE = yes
SRC += secure_toggle.c
# QMK's split RPC target trusts lengths and ids from the TRRS link; validate them.
SRC += split_rpc_guard.c

# The RP2040 bootloader source defines a strong ROM reset routine. Select
# QMK's custom hooks instead, and emit only the signed updater's app payload.
BOOTLOADER = custom
MCU_LDSCRIPT = RP2040_BKBOOT_APP
override LDSCRIPT := $(USER_PATH)/$(MCU_LDSCRIPT).ld
LDFLAGS += -L$(TOP_DIR)/platforms/chibios/boards/common/ld
FIRMWARE_FORMAT = bin
ifeq ($(strip $(BKBOOT_ROM_ESCAPE)), yes)
    # Signed escape app: VIA reboot enters the RP2040 ROM bootloader (bkboot_rom_escape.c).
    SRC += bkboot_rom_escape.c
    OPT_DEFS += -DWH1TEEND_BOOTSEL_VIA_ENABLE
else
    SRC += bkboot.c split_clone.c split_clone_core.c
    OPT_DEFS += -DBKBOOT_ENABLE
endif
DEFERRED_EXEC_ENABLE = yes
