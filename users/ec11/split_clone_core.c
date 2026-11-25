// Copyright 2026 wh1teend
// SPDX-License-Identifier: GPL-2.0-or-later

#include <stddef.h>
#include <string.h>
#include "split_clone.h"
#include "../../modules/wh1teend/common/protocol_generated.h"

#define PAGE WH1TEEND_BKBOOT_PAGE_BYTES
#define SECTOR WH1TEEND_BKBOOT_SECTOR_BYTES
#define STAGING WH1TEEND_BKBOOT_STAGING_OFFSET
#define HEADER WH1TEEND_BKFW_HEADER_BYTES

_Static_assert(SPLIT_CLONE_REQ_HEAD + SPLIT_CLONE_DATA_BYTES == sizeof(split_clone_req_t), "request layout");
_Static_assert(offsetof(split_clone_req_t, check) == 8 && offsetof(split_clone_reply_t, check) == 12, "checks cover the bytes before them");
_Static_assert(HEADER + WH1TEEND_BKBOOT_MAX_IMAGE <= WH1TEEND_BKBOOT_STAGING_BYTES, "a whole package fits in staging");

#define POLL_MS 50
#define PROBE_MS 200
// The other half may boot later; a lone half or one without split clone gives up after this.
#define PROBE_WINDOW_MS 20000
#define STEP_TIMEOUT_MS 15000
#define BURST 4
#define ATTEMPTS 3
#define COMMIT_REBOOT_MS 100
// bkboot on the other half erases and writes its app before QMK comes back.
#define VERIFY_DELAY_MS 1500
#define VERIFY_WINDOW_MS 20000

static uint32_t get_u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len) {
    while (len--) {
        crc ^= *data++;
        for (unsigned i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return crc;
}

static uint32_t req_check(const split_clone_req_t *req) {
    const uint32_t len = req->len <= SPLIT_CLONE_DATA_BYTES ? req->len : 0;
    return ~crc32_update(crc32_update(UINT32_MAX, (const uint8_t *)req, offsetof(split_clone_req_t, check)), req->data, len);
}

static uint32_t reply_check(const split_clone_reply_t *reply) {
    return ~crc32_update(UINT32_MAX, (const uint8_t *)reply, offsetof(split_clone_reply_t, check));
}

// Size of the installed package (header + image), or 0 without a bkboot header.
static uint32_t installed_size(void) {
    const uint8_t *h = clone_flash() + WH1TEEND_BKBOOT_HEADER_OFFSET;
    if (memcmp(h, WH1TEEND_BKFW_MAGIC, 4)) return 0;
    const uint32_t size = get_u32(h + WH1TEEND_BKFW_IMAGE_SIZE_OFFSET);
    return size && size <= WH1TEEND_BKBOOT_MAX_IMAGE ? HEADER + size : 0;
}

uint32_t split_clone_installed_version(void) {
    return installed_size() ? get_u32(clone_flash() + WH1TEEND_BKBOOT_HEADER_OFFSET + WH1TEEND_BKFW_VERSION_OFFSET) : 0;
}

// The package as a .bkfw: the stored header, then the image.
static void package_read(uint8_t *dst, uint32_t off, uint32_t len) {
    const uint8_t *flash = clone_flash();
    if (off < HEADER) {
        const uint32_t n = len < HEADER - off ? len : HEADER - off;
        memcpy(dst, flash + WH1TEEND_BKBOOT_HEADER_OFFSET + off, n);
        dst += n, off += n, len -= n;
    }
    memcpy(dst, flash + WH1TEEND_BKBOOT_APP_OFFSET + (off - HEADER), len);
}

// Receiver. The RPC handler runs in the split thread, which preempts the main
// loop; split_clone_rx_task() holds clone_lock() for each step, so the handler
// only ever sees state between steps.

enum { RX_IDLE, RX_ERASE, RX_RECEIVE, RX_COMMIT, RX_FAILED };

static struct {
    volatile uint8_t state;
    volatile bool    page_full;
    uint32_t         total, received, programmed, erased, crc, commit_at;
    // Why the last COMMIT (or a read-back) failed, and where; see CLONE_REPORT.
    uint8_t  fail_reason;
    uint32_t fail_at;
    uint8_t  page[PAGE];
} rx;

static void rx_handle(const split_clone_req_t *req, uint8_t req_len, split_clone_reply_t *reply) {
    *reply = (split_clone_reply_t){.magic = SPLIT_CLONE_MAGIC, .op = req->op, .tag = req->tag, .status = CLONE_ERROR};
    switch (req->op) {
        case CLONE_PROBE:
            reply->status = CLONE_OK;
            reply->value  = split_clone_installed_version();
            return;
        case CLONE_BEGIN:
            if (rx.page_full || rx.state == RX_COMMIT) {
                reply->status = CLONE_BUSY;
                return;
            }
            rx.state = RX_IDLE;
            if (req->offset < HEADER + 8 || req->offset > WH1TEEND_BKBOOT_STAGING_BYTES) return;
            rx.total    = req->offset;
            rx.received = rx.programmed = rx.erased = rx.fail_at = 0;
            rx.fail_reason                                       = CLONE_FAIL_NONE;
            rx.crc                                               = UINT32_MAX;
            rx.state                                             = RX_ERASE;
            reply->status                                        = CLONE_OK;
            return;
        case CLONE_STATUS:
            reply->value  = rx.received;
            reply->status = rx.state == RX_RECEIVE ? CLONE_OK : rx.state == RX_ERASE ? CLONE_BUSY : CLONE_ERROR;
            return;
        case CLONE_DATA: {
            reply->value = rx.received;
            if (rx.state != RX_RECEIVE) return;
            if (rx.page_full) {
                reply->status = CLONE_BUSY;
                return;
            }
            reply->status = CLONE_OK;
            // Out of order (a lost reply or a retransmit): the sender resumes from value.
            if (req->offset != rx.received) return;
            const uint32_t at = rx.received % PAGE, len = req->len;
            if (!len || len > SPLIT_CLONE_DATA_BYTES || req_len < SPLIT_CLONE_REQ_HEAD + len || at + len > PAGE || len > rx.total - rx.received) {
                reply->status = CLONE_ERROR;
                return;
            }
            memcpy(rx.page + at, req->data, len);
            rx.received += len;
            if (rx.received % PAGE == 0 || rx.received == rx.total) rx.page_full = true;
            reply->value = rx.received;
            return;
        }
        case CLONE_COMMIT:
            if (rx.state == RX_COMMIT) {
                reply->status = CLONE_OK; // repeated after a lost reply
                return;
            }
            if (rx.state != RX_RECEIVE) {
                if (rx.fail_reason == CLONE_FAIL_NONE) rx.fail_reason = CLONE_FAIL_STATE;
                return;
            }
            if (rx.received != rx.total) {
                rx.fail_reason = CLONE_FAIL_SHORT;
                return;
            }
            if (rx.page_full) {
                reply->status = CLONE_BUSY;
                return;
            }
            if (rx.programmed != rx.total || ~rx.crc != req->offset) {
                rx.fail_reason = rx.programmed != rx.total ? CLONE_FAIL_UNPROGRAMMED : CLONE_FAIL_CRC;
                rx.state       = RX_FAILED;
                return;
            }
            rx.state      = RX_COMMIT;
            rx.commit_at  = clone_now_ms();
            reply->status = CLONE_OK;
            return;
        case CLONE_REPORT: {
            const uint32_t fields[] = {rx.fail_reason, rx.received, rx.programmed, ~rx.crc, rx.fail_at, rx.state};
            if (req->offset >= sizeof fields / sizeof fields[0]) return;
            reply->status = CLONE_OK;
            reply->value  = fields[req->offset];
            return;
        }
    }
}

void split_clone_rx_handle(const split_clone_req_t *req, uint8_t req_len, split_clone_reply_t *reply) {
    if (req_len >= SPLIT_CLONE_REQ_HEAD && req->check == req_check(req)) {
        rx_handle(req, req_len, reply);
    } else {
        *reply = (split_clone_reply_t){.magic = SPLIT_CLONE_MAGIC, .op = req->op, .tag = req->tag, .status = CLONE_BUSY};
    }
    reply->protocol = SPLIT_CLONE_PROTOCOL;
    reply->check    = reply_check(reply);
}

void split_clone_rx_task(void) {
    clone_lock();
    if (rx.state == RX_ERASE) {
        clone_flash_erase(STAGING + rx.erased);
        rx.erased += SECTOR;
        if (rx.erased >= rx.total) rx.state = RX_RECEIVE;
    } else if (rx.page_full) {
        // Pages fill in order, so everything programmed so far ends on a page boundary.
        const uint32_t base = rx.programmed, len = rx.received - base;
        memset(rx.page + len, 0xff, PAGE - len);
        clone_flash_program(STAGING + base, rx.page);
        const uint8_t *back = clone_flash() + STAGING + base;
        if (memcmp(back, rx.page, len)) {
            rx.state       = RX_FAILED;
            rx.fail_reason = CLONE_FAIL_READBACK;
            rx.fail_at     = base;
        } else {
            rx.crc        = crc32_update(rx.crc, back, len);
            rx.programmed = rx.received;
        }
        rx.page_full = false;
    } else if (rx.state == RX_COMMIT && clone_now_ms() - rx.commit_at >= COMMIT_REBOOT_MS) {
        clone_unlock();
        clone_reboot_staged();
        return;
    }
    clone_unlock();
}

// Sender.

enum { TX_START, TX_PROBE, TX_BEGIN, TX_ERASE, TX_SEND, TX_COMMIT, TX_VERIFY, TX_END };

static struct {
    uint8_t                 phase, tag, attempts;
    uint32_t                total, version, crc, next, since, last;
    enum split_clone_result result;
    // Diagnostics only (split_clone_tx_report).
    uint8_t  last_op, last_status, retry_phase;
    uint16_t rpc_ok, rpc_failed;
    uint32_t peer_version;
    // Receiver fields (CLONE_REPORT order) read at the last retry; 0xffffffff if unread.
    uint32_t rx_fields[6];
} tx;

// A reply counts only if it is intact, answers this request and speaks our protocol.
static bool call(split_clone_req_t *req, uint8_t op, uint32_t offset, uint8_t len, split_clone_reply_t *reply) {
    req->op        = op;
    req->tag       = ++tx.tag;
    req->len       = len;
    req->reserved  = 0;
    req->offset    = offset;
    req->check     = req_check(req);
    const bool ok  = clone_rpc(req, SPLIT_CLONE_REQ_HEAD + len, reply) && reply->magic == SPLIT_CLONE_MAGIC && reply->check == reply_check(reply) && reply->protocol == SPLIT_CLONE_PROTOCOL && reply->op == op && reply->tag == req->tag;
    tx.last_op     = op;
    tx.last_status = ok ? reply->status : 0xff;
    ok ? ++tx.rpc_ok : ++tx.rpc_failed;
    return ok;
}

static void put_u32(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(v >> (8 * i));
}

void split_clone_tx_report(uint8_t page, uint8_t out[SPLIT_CLONE_REPORT_BYTES]) {
    if (page == 1) {
        out[0] = (uint8_t)tx.rx_fields[0];
        put_u32(out + 1, tx.rx_fields[1]);
        put_u32(out + 5, tx.rx_fields[2]);
        put_u32(out + 9, tx.rx_fields[3]);
        put_u32(out + 13, tx.crc);
        put_u32(out + 17, tx.rx_fields[4]);
        out[21] = (uint8_t)tx.rx_fields[5];
        return;
    }
    out[0] = tx.phase;
    out[1] = tx.result;
    out[2] = tx.attempts;
    out[3] = tx.retry_phase;
    out[4] = tx.last_op;
    out[5] = tx.last_status;
    put_u32(out + 6, tx.version);
    put_u32(out + 10, tx.peer_version);
    put_u32(out + 14, tx.next);
    put_u32(out + 18, tx.total);
    out[22] = (uint8_t)tx.rpc_ok, out[23] = (uint8_t)(tx.rpc_ok >> 8);
    out[24] = (uint8_t)tx.rpc_failed, out[25] = (uint8_t)(tx.rpc_failed >> 8);
}

void split_clone_tx_restart(void) {
    memset(&tx, 0, sizeof tx);
}

static enum split_clone_result finish(enum split_clone_result result) {
    tx.phase  = TX_END;
    tx.result = result;
    return result;
}

static void enter(uint8_t phase, uint32_t now) {
    tx.phase = phase;
    tx.since = tx.last = now;
}

static enum split_clone_result retry(uint32_t now) {
    tx.retry_phase = tx.phase;
    // Keep the receiver's view of the failure for the host before starting over;
    // last_op/last_status keep describing the failing call.
    const uint8_t op = tx.last_op, status = tx.last_status;
    for (uint32_t field = 0; field < 6; ++field) {
        split_clone_req_t   req = {0};
        split_clone_reply_t reply;
        tx.rx_fields[field] = call(&req, CLONE_REPORT, field, 0, &reply) && reply.status == CLONE_OK ? reply.value : UINT32_MAX;
    }
    tx.last_op     = op;
    tx.last_status = status;
    if (++tx.attempts >= ATTEMPTS) return finish(CLONE_FAILED);
    enter(TX_BEGIN, now);
    return CLONE_RUNNING;
}

enum split_clone_result split_clone_tx_task(void) {
    const uint32_t      now = clone_now_ms();
    split_clone_req_t   req = {0};
    split_clone_reply_t reply;
    if (tx.phase == TX_END) return tx.result;
    if (tx.phase == TX_START) {
        tx.total   = installed_size();
        tx.version = split_clone_installed_version();
        if (!tx.total) return finish(CLONE_NOT_NEEDED);
        enter(TX_PROBE, now - PROBE_MS);
        tx.since = now;
    }
    const uint32_t interval = tx.phase == TX_PROBE || tx.phase == TX_VERIFY ? PROBE_MS : tx.phase == TX_SEND ? 0 : POLL_MS;
    if (now - tx.last < interval) return CLONE_RUNNING;
    tx.last = now;

    switch (tx.phase) {
        case TX_PROBE:
            if (call(&req, CLONE_PROBE, 0, 0, &reply) && reply.status == CLONE_OK) {
                tx.peer_version = reply.value;
                if (reply.value >= tx.version) return finish(CLONE_NOT_NEEDED);
                tx.crc = UINT32_MAX;
                for (uint32_t off = 0; off < tx.total; off += SPLIT_CLONE_DATA_BYTES) {
                    const uint32_t n = tx.total - off < SPLIT_CLONE_DATA_BYTES ? tx.total - off : SPLIT_CLONE_DATA_BYTES;
                    package_read(req.data, off, n);
                    tx.crc = crc32_update(tx.crc, req.data, n);
                }
                tx.crc = ~tx.crc;
                enter(TX_BEGIN, now);
            } else if (now - tx.since >= PROBE_WINDOW_MS) {
                return finish(CLONE_NOT_NEEDED);
            }
            break;
        case TX_BEGIN:
            if (call(&req, CLONE_BEGIN, tx.total, 0, &reply) && reply.status == CLONE_OK) {
                enter(TX_ERASE, now);
            } else if (now - tx.since >= STEP_TIMEOUT_MS) {
                return retry(now);
            }
            break;
        case TX_ERASE:
            // The other half drops off the link while it erases.
            if (call(&req, CLONE_STATUS, 0, 0, &reply) && reply.status != CLONE_BUSY) {
                if (reply.status != CLONE_OK) return retry(now);
                tx.next = 0;
                enter(TX_SEND, now);
            } else if (now - tx.since >= STEP_TIMEOUT_MS) {
                return retry(now);
            }
            break;
        case TX_SEND:
            for (unsigned i = 0; i < BURST && tx.next < tx.total; ++i) {
                uint32_t len = tx.total - tx.next;
                if (len > SPLIT_CLONE_DATA_BYTES) len = SPLIT_CLONE_DATA_BYTES;
                if (len > PAGE - tx.next % PAGE) len = PAGE - tx.next % PAGE;
                package_read(req.data, tx.next, len);
                if (!call(&req, CLONE_DATA, tx.next, (uint8_t)len, &reply) || reply.status == CLONE_BUSY) break;
                if (reply.status != CLONE_OK || reply.value > tx.total) return retry(now);
                if (reply.value > tx.next) tx.since = now; // a resync backwards is not progress
                tx.next = reply.value;
            }
            if (tx.next == tx.total) {
                enter(TX_COMMIT, now);
            } else if (now - tx.since >= STEP_TIMEOUT_MS) {
                return retry(now);
            }
            break;
        case TX_COMMIT:
            if (call(&req, CLONE_COMMIT, tx.crc, 0, &reply) && reply.status != CLONE_BUSY) {
                if (reply.status != CLONE_OK) return retry(now);
                enter(TX_VERIFY, now);
            } else if (now - tx.since >= STEP_TIMEOUT_MS) {
                // The commit may have landed with its reply lost; verifying settles it.
                enter(TX_VERIFY, now);
            }
            break;
        case TX_VERIFY:
            // Before the reboot the other half still reports the old version, so wait it out.
            if (now - tx.since < VERIFY_DELAY_MS) break;
            if (call(&req, CLONE_PROBE, 0, 0, &reply) && reply.status == CLONE_OK) {
                return finish(reply.value >= tx.version ? CLONE_DONE : CLONE_FAILED);
            }
            if (now - tx.since >= VERIFY_DELAY_MS + VERIFY_WINDOW_MS) return finish(CLONE_FAILED);
            break;
    }
    return CLONE_RUNNING;
}
