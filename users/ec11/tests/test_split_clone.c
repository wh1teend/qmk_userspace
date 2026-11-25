// SPDX-License-Identifier: GPL-2.0-or-later
// Both halves in one process: side 0 is the USB half, side 1 the other half.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../split_clone_core.c"

#define FLASH_BYTES (STAGING + WH1TEEND_BKBOOT_STAGING_BYTES)
#define IMAGE_BYTES 90001u

static uint8_t             flashes[2][FLASH_BYTES];
static int                 side;
static uint32_t            now_ms, down_until;
static bool                link_up, no_handler, install_on_reboot;
static unsigned            rpc_count, reboots, drop_every, stale_every, corrupt_every;
static uint32_t            stuck_page;
static split_clone_reply_t shared_reply; // the other half's RPC reply buffer

const uint8_t *clone_flash(void) {
    return flashes[side];
}

static bool staging_range(uint32_t off, uint32_t len) {
    return side == 1 && off >= STAGING && off + len <= STAGING + WH1TEEND_BKBOOT_STAGING_BYTES;
}

void clone_flash_erase(uint32_t off) {
    assert(staging_range(off, SECTOR) && off % SECTOR == 0);
    memset(flashes[1] + off, 0xff, SECTOR);
}

void clone_flash_program(uint32_t off, const uint8_t page[256]) {
    assert(staging_range(off, PAGE) && off % PAGE == 0);
    for (unsigned i = 0; i < PAGE; ++i) {
        assert((flashes[1][off + i] & page[i]) == page[i]); // NOR only clears bits
        flashes[1][off + i] &= page[i];
    }
    if (off == stuck_page) {
        flashes[1][off] = 0xff; // this page fails its read-back once
        stuck_page      = 0;
    }
}

uint32_t clone_now_ms(void) {
    return now_ms;
}

void clone_lock(void) {}
void clone_unlock(void) {}

void clone_reboot_staged(void) {
    assert(side == 1);
    ++reboots;
    if (install_on_reboot) { // stands in for bkboot accepting the staged package
        const uint32_t size = get_u32(flashes[1] + STAGING + WH1TEEND_BKFW_IMAGE_SIZE_OFFSET);
        memcpy(flashes[1] + WH1TEEND_BKBOOT_HEADER_OFFSET, flashes[1] + STAGING, HEADER);
        memcpy(flashes[1] + WH1TEEND_BKBOOT_APP_OFFSET, flashes[1] + STAGING + HEADER, size);
    }
    memset(&rx, 0, sizeof rx); // RAM does not survive the reboot
    down_until = now_ms + 3000;
}

bool clone_rpc(const split_clone_req_t *req, uint8_t len, split_clone_reply_t *reply) {
    assert(side == 0 && len >= SPLIT_CLONE_REQ_HEAD && len <= sizeof *req);
    // A half with older firmware has a 32-byte RPC buffer: only DATA may exceed it.
    assert(req->op == CLONE_DATA || len <= 32);
    ++rpc_count;
    if (!link_up || now_ms < down_until) return false;
    if (drop_every && rpc_count % drop_every == 0) return false;
    if (!no_handler && !(stale_every && rpc_count % stale_every == 0)) {
        split_clone_req_t copy = *req;
        // The wire damages a request (payload or offset) on its way in.
        if (corrupt_every && rpc_count % corrupt_every == 0) {
            if (req->op == CLONE_DATA)
                copy.data[rpc_count % req->len] ^= 0x10;
            else
                copy.offset ^= 1;
        }
        side = 1;
        split_clone_rx_handle(&copy, len, &shared_reply);
        side = 0;
    }
    *reply = shared_reply;
    // ...or the reply on its way back.
    if (corrupt_every && rpc_count % corrupt_every == 1) reply->value ^= 0x40;
    return true;
}

static void install(int half, uint32_t version) {
    uint8_t *flash = flashes[half];
    for (uint32_t i = 0; i < HEADER; ++i)
        flash[WH1TEEND_BKBOOT_HEADER_OFFSET + i] = (uint8_t)(i * 7 + version);
    memcpy(flash + WH1TEEND_BKBOOT_HEADER_OFFSET, WH1TEEND_BKFW_MAGIC, 4);
    put_u32(flash + WH1TEEND_BKBOOT_HEADER_OFFSET + WH1TEEND_BKFW_VERSION_OFFSET, version);
    put_u32(flash + WH1TEEND_BKBOOT_HEADER_OFFSET + WH1TEEND_BKFW_IMAGE_SIZE_OFFSET, IMAGE_BYTES);
    for (uint32_t i = 0; i < IMAGE_BYTES; ++i)
        flash[WH1TEEND_BKBOOT_APP_OFFSET + i] = (uint8_t)(i * 31 + i / 251 + version);
}

static void reset(uint32_t usb_version, uint32_t other_version) {
    memset(&tx, 0, sizeof tx);
    memset(&rx, 0, sizeof rx);
    memset(&shared_reply, 0, sizeof shared_reply);
    memset(flashes, 0, sizeof flashes); // staging starts dirty: the receiver must erase it
    if (usb_version) install(0, usb_version);
    if (other_version) install(1, other_version);
    side       = 0;
    now_ms     = 1000;
    down_until = rpc_count = reboots = drop_every = stale_every = corrupt_every = stuck_page = 0;
    link_up = install_on_reboot = true;
    no_handler                  = false;
}

static enum split_clone_result run(unsigned rx_every) {
    for (unsigned i = 0; i < 2000000; ++i) {
        ++now_ms;
        const enum split_clone_result result = split_clone_tx_task();
        if (result != CLONE_RUNNING) return result;
        if (i % rx_every == 0 && now_ms >= down_until) {
            side = 1;
            split_clone_rx_task();
            side = 0;
        }
    }
    assert(!"split clone never settled");
    return CLONE_RUNNING;
}

static bool other_has(uint32_t version) {
    return !memcmp(flashes[1] + WH1TEEND_BKBOOT_HEADER_OFFSET, flashes[0] + WH1TEEND_BKBOOT_HEADER_OFFSET, HEADER) && !memcmp(flashes[1] + WH1TEEND_BKBOOT_APP_OFFSET, flashes[0] + WH1TEEND_BKBOOT_APP_OFFSET, IMAGE_BYTES) && get_u32(flashes[1] + WH1TEEND_BKBOOT_HEADER_OFFSET + WH1TEEND_BKFW_VERSION_OFFSET) == version;
}

int main(void) {
    // Same or newer firmware on the other half: nothing is sent or erased.
    reset(5, 5);
    assert(run(1) == CLONE_NOT_NEEDED && rpc_count == 1 && flashes[1][STAGING] == 0);
    reset(5, 6);
    assert(run(1) == CLONE_NOT_NEEDED && flashes[1][STAGING] == 0);
    // No bkboot package on this half: never touch the link.
    reset(0, 1);
    assert(run(1) == CLONE_NOT_NEEDED && rpc_count == 0);

    // A lone half, or a half whose firmware has no split clone, gives up quietly.
    reset(5, 4);
    link_up = false;
    assert(run(1) == CLONE_NOT_NEEDED && now_ms > PROBE_WINDOW_MS);
    reset(5, 4);
    no_handler = true;
    assert(run(1) == CLONE_NOT_NEEDED && reboots == 0);

    // Clean transfer: staged, committed, rebooted once, verified by version.
    reset(5, 4);
    assert(run(1) == CLONE_DONE && reboots == 1 && other_has(5));

    // Lost transactions, stale replies and a slow receiver still converge.
    reset(5, 4);
    drop_every  = 7;
    stale_every = 11;
    assert(run(3) == CLONE_DONE && reboots == 1 && other_has(5));

    // Damaged requests and replies in both directions are caught by their CRC and repeated.
    reset(5, 4);
    corrupt_every = 5;
    assert(run(1) == CLONE_DONE && tx.attempts == 0 && reboots == 1 && other_has(5));

    // A page that does not read back as written fails the transfer; the retry succeeds.
    reset(5, 4);
    stuck_page = STAGING + 4096;
    assert(run(1) == CLONE_DONE && tx.attempts == 1 && reboots == 1 && other_has(5));
    // The host can tell why the first attempt failed and where.
    uint8_t report[SPLIT_CLONE_REPORT_BYTES];
    split_clone_tx_report(1, report);
    assert(report[0] == CLONE_FAIL_READBACK && get_u32(report + 17) == 4096 && report[21] == RX_FAILED);

    // bkboot rejects the package: the other half comes back on its old version.
    reset(5, 4);
    install_on_reboot = false;
    assert(run(1) == CLONE_FAILED && reboots == 1 && !other_has(5));

    puts("split clone tests passed");
    return 0;
}
