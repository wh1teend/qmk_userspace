# SPDX-License-Identifier: GPL-2.0-or-later
# Firmware that runs behind the bkboot signed updater (github.com/wh1teend/kbboot):
# QMK's custom bootloader hooks (bkboot.c) instead of the RP2040 ROM routine, the
# bkboot app layout, and a .bin that scripts/sign-firmware.mjs turns into a signed package.
BOOTLOADER = custom
MCU_LDSCRIPT = RP2040_BKBOOT_APP
override LDSCRIPT := $(MODULE_PATH_BKBOOT)/$(MCU_LDSCRIPT).ld
LDFLAGS += -L$(TOP_DIR)/platforms/chibios/boards/common/ld
FIRMWARE_FORMAT = bin
ifeq ($(strip $(BKBOOT_ROM_ESCAPE)), yes)
    # Signed escape app: boot requests enter the RP2040 ROM bootloader.
    OPT_DEFS += -DBKBOOT_ROM_ESCAPE -DWH1TEEND_BOOTSEL_VIA_ENABLE
else
    OPT_DEFS += -DBKBOOT_ENABLE
endif
# With wh1teend/split_clone, the other half receives the signed package and
# installs it through its own bkboot (split_clone_bkboot.c).
SRC += $(MODULE_PATH_BKBOOT)/split_clone_bkboot.c
OPT_DEFS += -DSPLIT_CLONE_ADAPTER_EXTERNAL
# The VIA reboot request (wh1teend VIA custom values) enters bkboot; it waits
# for its reply to leave before the jump.
ifeq ($(strip $(VIA_ENABLE)), yes)
    include $(MODULE_PATH_BKBOOT)/../via_custom_values.mk
    DEFERRED_EXEC_ENABLE = yes
endif
