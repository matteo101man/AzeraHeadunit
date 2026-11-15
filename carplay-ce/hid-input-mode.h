/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_HID_INPUT_MODE_H
#define CP_HID_INPUT_MODE_H
#include "event-service.h"
#include "bplist-view.h"
typedef struct {CP_EVENT_SERVICE*service;uint32_t epoch,generation,active,armed,accepted,changes;} CP_HID_INPUT_MODE;
/* Serialized paired-event policy for the explicitly advertised 2a2a2a2a pen.
 * Begin on an accepted event service, initially unarmed. Default input mode 0
 * is supported; character/scrolling/dialpad modes are not disable commands and
 * are rejected without changing the previous mode or an active gesture.
 * Return HTTP-style status: 200 accepted/idempotent; 400 malformed/unsupported
 * mode; 404 other command/device; 470 no matching paired backend. A 404 may be
 * passed to another owner handler. Request bytes, parser workspace, context and
 * backend are disjoint and live throughout the synchronous call. The parser is
 * wiped on all returns; no raw request pointer survives. No service reentry.
 * This only arms policy; caller still requires usable video/input owners and
 * withdraws shared readiness on stop/disconnect. No HID capability is installed. */
uint32_t cp_hid_mode_begin(CP_HID_INPUT_MODE*,CP_EVENT_SERVICE*);
uint32_t cp_hid_mode_ready(CP_HID_INPUT_MODE*);
uint32_t cp_hid_mode_request(CP_HID_INPUT_MODE*,CP_BP_VIEW*,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);
void cp_hid_mode_stop(CP_HID_INPUT_MODE*);
#endif
