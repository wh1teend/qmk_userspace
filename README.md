# QMK Userspace

This is the QMK Userspace for the Bastard Keyboards keymaps.

You can read how to compile your own keymap on the official docs here: [https://docs.bastardkb.com/fw/compile-firmware.html](https://docs.bastardkb.com/fw/compile-firmware.html).

This branch (`uf2-clone`) builds plain RP2040 UF2 firmware, without the signed bootloader of `main`, and adds the `wh1teend/split_clone` module to every keymap: the `vendor` keymaps of all boards in `qmk.json`, and the Charybdis 3x6 and 3x5 `ec11` keymaps (rotary encoder, text slots, layer metadata, tap-hold and host OS profiles over VIA). Split clone flashes the other half over the TRRS cable. Licensed under [GPL-2.0-or-later](LICENSE), like QMK.

## Build

With the QMK CLI, GNU Make and ARM GNU Embedded GCC and binutils on `PATH`:

```sh
git clone --recursive -b uf2-clone https://github.com/wh1teend/qmk_userspace
git clone https://github.com/bastardkb/bastardkb-qmk qmk
git -C qmk checkout --detach 70912524452a217d056f22658713e3932a1f016b
git -C qmk submodule update --init --recursive
QMK_BUILD_CHECKOUT="$PWD/qmk" sh qmk_userspace/build-ec11.sh
```

The UF2 files land in `qmk_userspace/.build/`. The `vendor` keymaps build the usual way, `qmk userspace-compile` with this userspace.

## Flashing both halves

Plug in one half, enter its boot ROM drive (`QK_BOOT` on the keymap, Bootmagic, double-tap reset or the VIA reboot) and drop the UF2 on `RPI-RP2`. That is all: when the halves are connected, the half with USB compares its firmware image with the other half's (CRC-32 of the image) and, if they differ, streams it over the cable. The other half stages it at flash offset `0x100000`, checks the CRC, that it was built for the same keyboard, and that the boot ROM could start it (stage 2 CRC, vector table), then copies it over its own firmware from RAM and resets. The other half drops off the link meanwhile.

Split clone is a community module (`modules/wh1teend/split_clone/`) and does not depend on the `ec11` userspace: list `wh1teend/split_clone` in a keymap's `modules`. It needs an RP2040 split keyboard whose flash at `0x100000`-`0x131000` is free (the build fails if the wear-leveling store sits there), and firmware up to 196 KB. Its `config.h` raises the split RPC buffer to 140 bytes and pins the clone RPC to split transaction 30, so halves built from different keymaps or feature sets still find each other; the build fails if earlier transactions reach that slot. It also replaces QMK's split RPC target callbacks (`split_rpc_guard.c`): stock QMK copies request lengths and transaction ids from the link without bounds checks, and the guard drops a malformed RPC instead of overrunning the shared buffers.

While a clone runs, both halves pulse blue (RGB Matrix builds). Red means it failed: the USB half stays red until it restarts (replug, or the restart in the configurator), the other half until the next attempt. The other half also turns red when the sender goes quiet for 5 seconds mid-transfer, for example when the USB half reboots into its boot ROM drive.

There is no bootloader behind that copy. If the other half loses power during the few seconds it takes, it will not boot until it is flashed through its own BOOT button. A half can only receive this way once it runs firmware with split clone, so the first time, flash both halves.

The `ec11` keymaps also give every other split transaction a fixed number (`users/ec11/split_transaction_ids.h`, adapted from
[Quentin LEBASTARD's table](https://github.com/bstiq/qmk_userspace_bstiq/blob/main/modules/bastardkb/argos/split_transaction_ids.h)),
so turning a split feature on or off does not renumber the link. A transaction only one
half's build has is still unanswered by the other, so a build that enables a
new split feature should also reach the other half by USB. Firmware from this
branch and from `main` (signed, split clone protocol 2) do not clone to each other.
