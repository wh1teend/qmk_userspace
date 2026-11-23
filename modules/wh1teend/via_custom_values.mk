# SPDX-License-Identifier: GPL-2.0-or-later
# Either module may be enabled alone, but QMK permits only one strong VIA hook.
ifndef WH1TEEND_VIA_CUSTOM_VALUES_INCLUDED
WH1TEEND_VIA_CUSTOM_VALUES_INCLUDED := 1
wh1teend_via_custom_values_src := $(dir $(lastword $(MAKEFILE_LIST)))via_custom_values.c
SRC += $(wh1teend_via_custom_values_src)
endif
