/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_RESOURCE_H
#define CP_AUDIO_RESOURCE_H
#include "event-service.h"
#include "bplist-view.h"
enum {CP_AUDIO_OWNER_NONE=0,CP_AUDIO_OWNER_PHONE=1,CP_AUDIO_OWNER_ACCESSORY=2};
typedef struct {CP_EVENT_SERVICE*service;uint32_t epoch,generation,active,known,entity,permanent,accepted,revision;} CP_AUDIO_RESOURCE;
/* Paired event modesChanged snapshots for main audio resource 2. Current entity
 * controls phone ownership, not permanentEntity or a changeModes response.
 * Unknown is unavailable; duplicates are idempotent. Entire plist validated,
 * malformed/duplicate audio entries reject atomically. Caller serializes
 * parser/owner; borrowed message dies at return and parser is always erased.
 * Phone ownership is only one prerequisite: it never acquires local factory
 * audio, opens a device or grants microphone permission. No requests emitted. */
uint32_t cp_audio_resource_begin(CP_AUDIO_RESOURCE*,CP_EVENT_SERVICE*);
uint32_t cp_audio_resource_valid(CP_AUDIO_RESOURCE*);
uint32_t cp_audio_resource_allowed(CP_AUDIO_RESOURCE*);
uint32_t cp_audio_resource_request(CP_AUDIO_RESOURCE*,CP_BP_VIEW*,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);
void cp_audio_resource_stop(CP_AUDIO_RESOURCE*);
#endif
