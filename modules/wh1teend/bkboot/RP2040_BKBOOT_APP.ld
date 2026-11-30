/* SPDX-License-Identifier: Apache-2.0
 * Derived from ChibiOS RP2040_FLASH_TIMECRIT.ld, copyright 2006–2021 Giovanni Di Sirio.
 */
MEMORY
{
    flash0 (rx) : ORIGIN = 0x00000000, LENGTH = 16K
    flash1 (rx) : ORIGIN = 0x10010000, LENGTH = 192K
    flash2 (rx) : ORIGIN = 0, LENGTH = 0
    flash3 (rx) : ORIGIN = 0, LENGTH = 0
    flash4 (rx) : ORIGIN = 0, LENGTH = 0
    flash5 (rx) : ORIGIN = 0, LENGTH = 0
    flash6 (rx) : ORIGIN = 0, LENGTH = 0
    flash7 (rx) : ORIGIN = 0, LENGTH = 0
    ram0 (wx) : ORIGIN = 0x20000000, LENGTH = 256K
    ram1 (wx) : ORIGIN = 0x00000000, LENGTH = 256K
    ram2 (wx) : ORIGIN = 0, LENGTH = 0
    ram3 (wx) : ORIGIN = 0, LENGTH = 0
    ram4 (wx) : ORIGIN = 0x20040000, LENGTH = 4K
    ram5 (wx) : ORIGIN = 0x20041000, LENGTH = 4K
    ram6 (wx) : ORIGIN = 0, LENGTH = 0
    ram7 (wx) : ORIGIN = 0x20041f00, LENGTH = 256
}

REGION_ALIAS("VECTORS_FLASH", flash1);
REGION_ALIAS("VECTORS_FLASH_LMA", flash1);
REGION_ALIAS("XTORS_FLASH", flash1);
REGION_ALIAS("XTORS_FLASH_LMA", flash1);
REGION_ALIAS("TEXT_FLASH", flash1);
REGION_ALIAS("TEXT_FLASH_LMA", flash1);
REGION_ALIAS("RODATA_FLASH", flash1);
REGION_ALIAS("RODATA_FLASH_LMA", flash1);
REGION_ALIAS("VARIOUS_FLASH", flash1);
REGION_ALIAS("VARIOUS_FLASH_LMA", flash1);
REGION_ALIAS("RAM_INIT_FLASH_LMA", flash1);
REGION_ALIAS("MAIN_STACK_RAM", ram4);
REGION_ALIAS("PROCESS_STACK_RAM", ram4);
REGION_ALIAS("C1_MAIN_STACK_RAM", ram5);
REGION_ALIAS("C1_PROCESS_STACK_RAM", ram5);
REGION_ALIAS("DATA_RAM", ram0);
REGION_ALIAS("DATA_RAM_LMA", flash1);
REGION_ALIAS("BSS_RAM", ram0);
REGION_ALIAS("HEAP_RAM", ram0);

/* QMK's wear-leveling driver copies the installed flash re-entry code to RAM. */
BOOT2_ROM = 0x10000000;
SECTIONS { /DISCARD/ : { *(.boot2 .boot2.*) } }

INCLUDE rules_stacks.ld
INCLUDE rules_stacks_c1.ld
INCLUDE RP2040_rules_code_with_boot2.ld
INCLUDE RP2040_rules_data_with_timecrit.ld
INCLUDE rules_memory.ld

ASSERT(__vectors_base__ == 0x10010000, "bkboot requires the app vector table first")
ASSERT(__textvectors_base__ == __vectors_base__, "bkboot requires XIP vectors")
