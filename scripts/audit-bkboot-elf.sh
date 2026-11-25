#!/bin/sh
set -eu

[ "$#" -gt 0 ] || { echo 'Usage: sh scripts/audit-bkboot-elf.sh <app.elf> [...]' >&2; exit 2; }
for elf do
    fail() { echo "$elf: $1" >&2; exit 1; }
    symbols=$(arm-none-eabi-nm -a "$elf")
    sections=$(arm-none-eabi-objdump -h "$elf")
    disassemble() { arm-none-eabi-objdump -d --disassemble="$1" "$elf"; }

    printf '%s\n' "$sections" | grep -Eq '[[:space:]]\.vectors[[:space:]]+[[:xdigit:]]+[[:space:]]+10010000[[:space:]]+10010000[[:space:]]' || fail 'app vector address changed'
    if printf '%s\n' "$sections" | grep -Eq '[[:space:]]\.boot2([[:space:]]|\.)'; then fail 'app embeds stage 2'; fi
    printf '%s\n' "$symbols" | grep -q '^10000000 A BOOT2_ROM$' || fail 'flash driver must use installed boot2'
    printf '%s\n' "$symbols" | grep -q ' T bootloader_jump$' || fail 'custom bootloader hook missing'
    printf '%s\n' "$symbols" | grep -q ' W __late_init$' || fail 'weak late-init hook was replaced'
    disassemble __late_init | grep -Eq '[[:space:]]bx[[:space:]]+lr$' || fail 'late init must return without entering ROM'
    if printf '%s\n' "$symbols" | grep -Eiq 'reset_usb_boot|rom_func_lookup|rom_data_lookup|magic_location|magic_token'; then
        fail 'unexpected ROM boot or double-tap symbol'
    fi
    disassembly=$(arm-none-eabi-objdump -d "$elf")
    # The Pico SDK's inline ROM table lookup emits 'UB' as 0x4255 with the pinned compiler.
    if printf '%s\n' "$disassembly" | grep -Eiq '\.word[[:space:]]+0x0*4255([[:space:]]|$)|#(0x4255|16981)([^[:xdigit:]]|$)'; then
        fail 'RP2040 ROM USB BOOT lookup code found'
    fi
    for hook in reset_keyboard bootmagic_scan reboot_to_bootloader; do
        disassemble "$hook" | grep -q '<bootloader_jump>' || fail "$hook does not route to bkboot"
    done
    reset=$(disassemble bootloader_jump)
    printf '%s\n' "$reset" | grep -Eq '\.word[[:space:]]+0x40058000' || fail 'watchdog base missing'
    printf '%s\n' "$reset" | grep -Eq '\.word[[:space:]]+0x424b4254' || fail 'bkboot scratch magic missing'
    printf '%s\n' "$reset" | grep -Eq '[[:space:]]str[[:space:]].*\[r[0-9]+, #12\]' || fail 'watchdog scratch[0] write missing'
    printf '%s\n' "$reset" | grep -q '<mcu_reset>' || fail 'bootloader hook does not reset the MCU'
    disassemble mcu_reset | grep -q '<watchdog_reboot>' || fail 'MCU reset does not use the watchdog'
    disassemble backing_store_read_bulk | grep -q '0x101c0000' || fail 'Argos flash backing layout changed'
    printf '%s\n' "$elf: app vectors 0x10010000; no embedded stage 2, ROM USB boot hook, or 0x4255 lookup"
    printf '%s\n' "$reset" | awk '/^Disassembly of section \.data:/ { exit } /<bootloader_jump>:/ { show=1 } show && NF { print }'
done
