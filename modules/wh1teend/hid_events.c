// SPDX-License-Identifier: GPL-2.0-or-later
#include "hid_events.h"

#include "raw_hid.h"
#include "usb_descriptor.h"

_Static_assert(RAW_EPSIZE == WH1TEEND_REPORT_SIZE, "Event report length must match raw HID");

#if defined(COMMUNITY_MODULE_LAYER_META_ENABLE) && defined(COMMUNITY_MODULE_TEXT_SLOTS_ENABLE)
static bool prefer_layer = true;
#endif

// Both producers share one dequeue/send per scan. Alternate when both are ready;
// layers are a coalesced mailbox, while text is a FIFO of immutable snapshots.
#if defined(COMMUNITY_MODULE_LAYER_META_ENABLE)
void housekeeping_task_layer_meta(void) {
#else
void housekeeping_task_text_slots(void) {
#endif
    uint8_t report[WH1TEEND_REPORT_SIZE];
#if defined(COMMUNITY_MODULE_LAYER_META_ENABLE) && defined(COMMUNITY_MODULE_TEXT_SLOTS_ENABLE)
    bool have_layer = prefer_layer && layer_meta_next_event(report);
    if (!have_layer && !text_slots_next_event(report)) {
        if (prefer_layer || !layer_meta_next_event(report)) {
            return;
        }
        have_layer = true;
    }
    prefer_layer = !have_layer;
#elif defined(COMMUNITY_MODULE_LAYER_META_ENABLE)
    if (!layer_meta_next_event(report)) {
        return;
    }
#else
    if (!text_slots_next_event(report)) {
        return;
    }
#endif
    raw_hid_send(report, sizeof(report));
}
