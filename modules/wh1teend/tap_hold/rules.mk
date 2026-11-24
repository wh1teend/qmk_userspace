# SPDX-License-Identifier: GPL-2.0-or-later
include $(MODULE_PATH_TAP_HOLD)/../via_custom_values.mk

ifneq ($(MODULE_PATH_ARGOS),)
# Preserve Argos's strong callbacks as fallbacks without modifying its sources.
wh1teend_tap_bridge := $(MODULE_PATH_TAP_HOLD)/argos_tap_bridge.h
wh1teend_argos_objects := $(INTERMEDIATE_OUTPUT)/$(MODULE_PATH_ARGOS)/argos.o $(INTERMEDIATE_OUTPUT)/argos_tapdance.o
$(wh1teend_argos_objects): FILE_SPECIFIC_CFLAGS += -include $(wh1teend_tap_bridge)
$(wh1teend_argos_objects): $(wh1teend_tap_bridge) $(MODULE_PATH_TAP_HOLD)/rules.mk
endif
