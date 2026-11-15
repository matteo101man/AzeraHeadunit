/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_RESOURCE_GATE_H
#define CP_AUDIO_RESOURCE_GATE_H
#include "audio-resource.h"
#include "audio-stream.h"
typedef struct {
 CP_AUDIO_RESOURCE*resource;const uint32_t*factory_lease;
 uint32_t epoch,generation,active,factory_generation,next_generation,output_lease,grants,revocations;
} CP_AUDIO_RESOURCE_GATE;
/* Same serialized owner as events/playback. Caller retains this context and
 * independent local resource lease until all consumers retire. Bind its
 * stable &output_lease to CP_AUDIO_RECEIVER; step the gate BEFORE receiver and
 * gated TCP. Unknown/foreign audio ownership or zero factory lease yields 0.
 * Only BOTH current phone ownership and local authority yield an output token.
 * Any authority change revokes/rotates that token. Merely permanent metadata
 * changes do not interrupt playback. Stop withdraws output immediately and
 * preserves the monotonic token ledger; no token wrap or old-token recycling.
 * Never treats ACKs as grants or acquires/changes any factory/phone resource. */
uint32_t cp_audio_resource_gate_begin(CP_AUDIO_RESOURCE_GATE*,CP_AUDIO_RESOURCE*,const uint32_t*factory_lease);
uint32_t cp_audio_resource_gate_step(CP_AUDIO_RESOURCE_GATE*);
void cp_audio_resource_gate_stop(CP_AUDIO_RESOURCE_GATE*);
#endif
