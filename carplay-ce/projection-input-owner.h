/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_PROJECTION_INPUT_OWNER_H
#define CP_PROJECTION_INPUT_OWNER_H
#include "projection-input.h"
#include "touch-input.h"
typedef struct {CP_TOUCH_INPUT touch;uint32_t session,epoch,revision,cancel_serial,client,last_sequence,active,suspended;} CP_PROJECTION_INPUT_OWNER;
typedef struct {uint32_t session,epoch,revision,client,cancel_serial;CP_PROJECTION_INPUT_EVENT event;uint32_t has_event,cancel_only;} CP_PROJECTION_INPUT_WORK;
/* Mutex split: take/publish/ack mutate shared storage under lock. apply/step
 * access the receiver-owned touch/event backend outside it. At most one work
 * item outstanding; caller serializes owner and checks acknowledgments. Retain
 * owner and backend until stop. Begin requires an explicit backend and matching
 * viewport/HID descriptor; only an owner with a rendered usable surface may
 * publish this map. This module does not establish that video capability.
 * Pending input older than 500ms cancels its gesture rather than replaying it.
 * On leave, replacement client or cancel, all-up precedes subsequent input.
 * Disconnect stop clears shared readiness and input; it never stops backend. */
uint32_t cp_projection_input_owner_begin(CP_PROJECTION_INPUT_OWNER*,CP_EVENT_SERVICE*,const CP_TOUCH_VIEWPORT*,uint32_t session,uint32_t revision);
uint32_t cp_projection_input_owner_publish(CP_PROJECTION_INPUT_OWNER*,CP_PROJECTION_INPUT_SHARED*,uint32_t now);
uint32_t cp_projection_input_owner_take(CP_PROJECTION_INPUT_OWNER*,CP_PROJECTION_INPUT_SHARED*,CP_PROJECTION_INPUT_WORK*,uint32_t now);
uint32_t cp_projection_input_owner_apply(CP_PROJECTION_INPUT_OWNER*,const CP_PROJECTION_INPUT_WORK*,uint32_t now);
uint32_t cp_projection_input_owner_ack(CP_PROJECTION_INPUT_OWNER*,CP_PROJECTION_INPUT_SHARED*,const CP_PROJECTION_INPUT_WORK*,uint32_t result,uint32_t now);
void cp_projection_input_owner_stop(CP_PROJECTION_INPUT_OWNER*,CP_PROJECTION_INPUT_SHARED*);
#endif
