# QMK Userspace

This is the QMK Userspace for the Bastard Keyboards keymaps.

You can read how to compile your own keymap on the official docs here: [https://docs.bastardkb.com/fw/compile-firmware.html](https://docs.bastardkb.com/fw/compile-firmware.html).

## Signed ec11 firmware (RP2040)

The `ec11` builds for Charybdis 3x6 and 3x5 `splinktegrated_rev1` are **bkboot apps**,
not standalone UF2s. The app starts at `0x10010000`, occupies at most 192 KiB,
and uses the installed bootloader's stage 2. Its signed header is provisioned
at `0x10040000`. Argos retains its existing 256 KiB of settings storage starting
at `0x101C0000`.

### Build and verify

From this userspace, use the pinned BastardKB QMK checkout (or an isolated copy
of it). The temporary QMK CLI config keeps the global settings untouched:

```sh
qmk_cli_config=$(mktemp)
qmk --config-file "$qmk_cli_config" config "user.qmk_home=$QMK_BUILD_CHECKOUT"
export QMK_USERSPACE="$PWD"
for size in 3x6 3x5; do
    qmk --config-file "$qmk_cli_config" compile \
        -kb "bastardkb/charybdis/$size/splinktegrated_rev1" -km ec11 \
        -j 1 -e "BUILD_DIR=$PWD/.build"
done
rm "$qmk_cli_config"
sh scripts/audit-bkboot-elf.sh .build/*_ec11.elf
node --test scripts/*.test.mjs
```

Set `QMK_BUILD_CHECKOUT` to the absolute QMK path and have the ARM GCC and
binutils toolchain on `PATH`. The audit checks the relocated vectors, watchdog
scratch handoff, absence of the ROM USB BOOT lookup, and that QMK's boot key,
Bootmagic and VIA updater command all call the custom hook. Double-tap reset is
disabled; physical BOOT remains available for recovery. This is a signed update
path, not hardware secure boot.

### Provision and sign

For an owner's key, `openssl genpkey -algorithm ed25519` produces an Ed25519
PKCS#8 PEM. Send its output directly into your secret manager's secure import
flow; do not print the key, redirect it to a file, or commit it. Build bkboot
with the matching raw 32-byte public key and exact board ID. Start update
versions at 1 and increase them for each release.

```sh
board=bastardkb/charybdis/3x6/splinktegrated_rev1:ec11
BKBOOT_SIGNING_KEY='op://<vault>/<item>/<PEM-field>' op run -- \
    node scripts/sign-firmware.mjs \
    .build/bastardkb_charybdis_3x6_splinktegrated_rev1_ec11.bin update.bkfw "$board" any 1
node scripts/combine-firmware.mjs path/to/bkboot.uf2 update.bkfw first-install.uf2
```

Use the matching board ID and binary for 3x5. The signing tool expects the PEM
in `BKBOOT_SIGNING_KEY`; only the signed package is written. The combined UF2
installs bootloader, app and signed header from the RP2040 boot ROM. Write it
with a verifying flasher (the configurator's `/firmware` page or
`picotool load -v`): a plain Finder/`cp` copy to `RPI-RP2` once left bkboot
without a valid app on macOS. Subsequent signed updates use only the `.bkfw`
through the configurator.

Boards whose BOOT button is not reachable (e.g. a Splinky under an Elite-C
holder) cannot enter the boot ROM once bkboot is installed. Building with
`-e BKBOOT_ROM_ESCAPE=yes` produces an app whose VIA reboot enters the boot ROM
instead; signed and installed through bkboot, it lets the configurator flash
unsigned firmware again. Do not publish it as a regular update.

For local integration verification, with CMake and an initialized Pico SDK
1.5.1 on hand:

```sh
node scripts/build-dev-artifacts.mjs "$BKBOOT_CHECKOUT" "$PICO_SDK_PATH"
```

This creates one throwaway key in memory and writes separately provisioned
bootloader, `.bkfw`, and combined UF2 files for both boards under `dist-dev/`,
along with the test public key for independent verification.
**Never distribute DEV artifacts.** The DEV private key is discarded when the
script exits, so another run's key and bootloaders cannot verify those packages.

### Updating both halves

Update only the half with USB. On its next start it asks the other half for its
installed version over the split link (`split_clone.c`); if that one is older,
it streams its own signed header and image there. The other half stages the
package at flash offset `0x100000` (outside the app and settings) and reboots
into bkboot, which checks signature, board, half and rollback floor and installs
it exactly like a USB update. Nothing is sent when the versions match, the other
half is newer, or its firmware has no split clone (it gives up after 20 seconds).
The other half drops off the link for a few seconds while it erases and installs.

A half can only receive this way once it already runs bkboot and firmware with
split clone, so the first such release goes to both halves separately. If the
other half loses power mid-install, bkboot there waits for a USB update; plug
that half in and update it from the configurator.

Stock QMK's split RPC target copies request lengths and transaction ids from
the link without bounds checks. `split_rpc_guard.c` replaces those two target
callbacks before the split link starts, so a malformed RPC on the TRRS cable is
dropped instead of overrunning the shared buffers.