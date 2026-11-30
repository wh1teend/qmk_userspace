# QMK Userspace

This is the QMK Userspace for the Bastard Keyboards keymaps.

You can read how to compile your own keymap on the official docs here: [https://docs.bastardkb.com/fw/compile-firmware.html](https://docs.bastardkb.com/fw/compile-firmware.html).

This fork adds the Charybdis 3x6 and 3x5 `ec11` firmware: text slots, layer metadata, tap-hold and host OS profiles over VIA, and signed updates through [bkboot](https://github.com/wh1teend/kbboot). The [configurator](https://github.com/wh1teend/kb-configurator) edits and flashes it from the browser. Licensed under [GPL-2.0-or-later](LICENSE), like QMK.

## Build it with your own key

> **Read first:** bkboot installs only packages signed with the key it was built with. With your own key, official `.bkfw` updates will not install, and the other way round. After bkboot is installed, the RP2040 boot ROM is reachable only through the physical BOOT button (or SWD). If your controller's BOOT button is covered (e.g. a Splinky under an Elite-C holder), going back to other firmware needs an escape app signed by the same key (see below).

You need ARM GNU Embedded GCC 8.5 with binutils, the QMK CLI, CMake 3.18+ and a current Node.js (releases use 26). Fetch the sources at the commits releases use:

```sh
git clone --recursive https://github.com/wh1teend/qmk_userspace
git clone https://github.com/wh1teend/kbboot
git clone https://github.com/bastardkb/bastardkb-qmk qmk
git -C qmk checkout --detach 70912524452a217d056f22658713e3932a1f016b
git -C qmk submodule update --init --recursive
git clone -b 1.5.1 --recursive https://github.com/raspberrypi/pico-sdk
```

For a given release, also run `git -C qmk_userspace checkout fw-v<N>` and `git -C kbboot checkout fw-v<N>`.

Create an Ed25519 key once and keep it outside every repository (or in a secret manager). Anyone holding it can sign firmware for boards that trust it, and losing it means boards with a covered BOOT button can no longer be updated, so back it up somewhere offline. The command below never replaces an existing key:

```sh
mkdir -p ~/.bkboot
# Skips an existing key; the "wx" flag also refuses to overwrite one created meanwhile.
[ -e ~/.bkboot/owner.pem ] || node -e 'const c = require("crypto"); require("fs").writeFileSync(process.argv[1], c.generateKeyPairSync("ed25519").privateKey.export({ type: "pkcs8", format: "pem" }), { flag: "wx", mode: 0o600 })' ~/.bkboot/owner.pem
pub=$(node -e 'const c = require("crypto"); console.log(Buffer.from(c.createPublicKey(require("fs").readFileSync(process.argv[1])).export({ format: "jwk" }).x, "base64url").toString("hex"))' ~/.bkboot/owner.pem)
```

Build bkboot with that public key, then the firmware, then sign and combine (repeat with `3x5` for the Charybdis Nano):

```sh
size=3x6
board=bastardkb/charybdis/$size/splinktegrated_rev1:ec11
cmake -S kbboot -B build-bkboot-$size -DPICO_SDK_PATH="$PWD/pico-sdk" -DBKBOOT_BOARD_ID="$board" \
    -DBKBOOT_HALF=0 -DBKBOOT_APP_REGION_END=0x101C0000 -DBKBOOT_PUBLIC_KEY_HEX="$pub"
cmake --build build-bkboot-$size --parallel
QMK_BUILD_CHECKOUT="$PWD/qmk" sh qmk_userspace/build-ec11.sh
BKBOOT_SIGNING_KEY="$(cat ~/.bkboot/owner.pem)" node qmk_userspace/scripts/sign-firmware.mjs \
    qmk_userspace/.build/bastardkb_charybdis_${size}_splinktegrated_rev1_ec11.bin charybdis-$size-v1.bkfw "$board" any 1
node qmk_userspace/scripts/combine-firmware.mjs build-bkboot-$size/bkboot.uf2 charybdis-$size-v1.bkfw charybdis-$size-first-install.uf2
```

Install `charybdis-$size-first-install.uf2` once on each half: hold BOOT while plugging it in and write it with the configurator's Firmware page or `picotool load -v` (not a Finder copy). Later updates are a `.bkfw` signed with a higher version number, uploaded on the Firmware page to the USB half; the other half follows over the TRRS cable.

## Signed ec11 firmware (RP2040)

The `ec11` builds for Charybdis 3x6 and 3x5 `splinktegrated_rev1` are **bkboot apps**,
not standalone UF2s. That comes from the `wh1teend/bkboot` community module
(`modules/wh1teend/bkboot/`), not from the `ec11` userspace: any RP2040 keymap
that lists it becomes a bkboot app. The app starts at `0x10010000`, occupies at
most 192 KiB, and uses the installed bootloader's stage 2. Its signed header is
provisioned at `0x10040000`. Argos retains its existing 256 KiB of settings
storage starting at `0x101C0000`.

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
node scripts/combine-firmware.mjs path/to/bkboot.uf2 update.bkfw first-install.uf2   # bkboot.uf2 from github.com/wh1teend/kbboot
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

Update only the half with USB. Split clone is the community module
[wh1teend/qmk_split_clone](https://github.com/wh1teend/qmk_split_clone)
(submodule at `modules/wh1teend/split_clone/`); `wh1teend/bkboot` plugs in its
image adapter (`split_clone_bkboot.c`). On start, the USB half asks the other
half for its installed version over the split link; if that one is older, it
streams its own signed header and image there. The other half stages the
package at flash offset `0x100000` (outside the app and settings) and reboots
into bkboot, which checks signature, board, half and rollback floor and installs
it exactly like a USB update. Nothing is sent when the versions match, the other
half is newer, or its firmware has no split clone (it gives up after 20 seconds).
The other half drops off the link for a few seconds while it erases and installs.
Both halves pulse blue meanwhile, green when it is done, red when it failed.

A half can only receive this way once it already runs bkboot and firmware with
the same split clone protocol, so the first such release goes to both halves
separately. If the other half loses power mid-install, bkboot there waits for a
USB update; plug that half in and update it from the configurator.

The `ec11` keymaps give split transactions fixed numbers (`users/ec11/split_transaction_ids.h`, adapted from
[Quentin LEBASTARD's table](https://github.com/bstiq/qmk_userspace_bstiq/blob/main/modules/bastardkb/argos/split_transaction_ids.h)),
so turning a split feature on or off does not renumber the link; split clone
pins its own transaction (30) either way. The firmware that introduces the fixed
table still renumbers it once: flash both halves over USB for that release. A
transaction only one half's build has is still unanswered by the other, so a
build that enables a new split feature should also reach the other half by USB.

Stock QMK's split RPC target copies request lengths and transaction ids from
the link without bounds checks. The split clone module replaces those two target
callbacks before the split link starts, so a malformed RPC on the TRRS cable is
dropped instead of overrunning the shared buffers.