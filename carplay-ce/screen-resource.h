/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_RESOURCE_H
#define CP_SCREEN_RESOURCE_H
#include "event-service.h"
#include "bplist-view.h"
enum {CP_SCREEN_NONE=0,CP_SCREEN_PHONE=1,CP_SCREEN_ACCESSORY=2};
typedef struct {CP_EVENT_SERVICE*service;uint32_t epoch,generation,active,known,entity,permanent,accepted,revision;} CP_SCREEN_RESOURCE;
/* Paired, serialized main-screen modesChanged notifications only. Current
 * entity, not permanentEntity, controls presentation/input. Unknown ownership
 * is unavailable. Audio/app-state notifications pass through as 404. Snapshot
 * validation is atomic; malformed/duplicate main-screen entries change nothing.
 * This consumes notifications, not a grant fabricated from changeModes ACKs.
 * Workspace and request are borrowed/disjoint; parser is erased on all returns.
 * No OS calls, factory takeover, video/audio ownership or resource requests. */
uint32_t cp_screen_resource_begin(CP_SCREEN_RESOURCE*,CP_EVENT_SERVICE*);
uint32_t cp_screen_resource_allowed(CP_SCREEN_RESOURCE*);
uint32_t cp_screen_resource_request(CP_SCREEN_RESOURCE*,CP_BP_VIEW*,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);
void cp_screen_resource_stop(CP_SCREEN_RESOURCE*);
#endif
