/* SPDX-License-Identifier: GPL-3.0-or-later
 * Command shapes follow LIVI stack/events.rs by Lasse Heitgres. */
#ifndef CP_EVENT_SERVICE_H
#define CP_EVENT_SERVICE_H
#include "event-ip6.h"
#include "event-message.h"
#define CP_EVENT_COMMAND_MAX 8192u
#define CP_EVENT_HID_MAX 512u
#define CP_EVENT_PENDING 8u
typedef uint32_t (*CP_EVENT_REQUEST)(void*user,uint32_t epoch,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);
typedef void (*CP_EVENT_RESPONSE)(void*user,uint32_t epoch,uint32_t sequence,uint32_t status,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);
typedef struct {CP_EVENT_REQUEST request;CP_EVENT_RESPONSE response;void*user;} CP_EVENT_SERVICE_CONFIG;
typedef struct {uint32_t sequence,phase,deadline;} CP_EVENT_TRANSACTION;
typedef struct {
 CP_EVENT_IP6*event;const uint32_t*lease;CP_EVENT_SERVICE_CONFIG config;
 CP_EVENT_MESSAGE message;CP_RTSP_BUILD tx;CP_BP_BUILD plist;
 CP_EVENT_TRANSACTION pending[CP_EVENT_PENDING];
 uint32_t epoch,generation,active,error,next_sequence,inflight,tx_kind,tx_slot,tx_deadline,delivery_slot,delivery_token,plain_offset;
 uint32_t commands,committed,requests,responses,ignored,informational,handler_errors;
} CP_EVENT_SERVICE;
/* Exclusive serialized event plaintext/send owner. Initially zeroed; allocate
 * outside the small CE stack. Begin only on a committed, accepted paired event
 * connection. Event/config/lease/callback storage must remain valid through stop.
 * All contexts/arguments are disjoint. Callbacks borrow raw owned message bytes
 * only through their synchronous call and must not reenter this service/owner.
 * No request handler means 404, not an implicit successful application action.
 * Responses never get an acknowledgment; only a final response matching a fully
 * committed command completes its slot. Eight slots allow out-of-order replies.
 * One pending plaintext transmit frame; commands backpressure instead of growing
 * queues. Command queue/transport deadline 10s, final-reply deadline 8s.
 * Fatal parser/transport/timeout errors stop both service and its own backend.
 * Stop before freeing/reusing either context; stale stop never touches a
 * replacement backend generation. Only sequence/token counters and diagnostics
 * survive; no message, callback, body or pending transaction survives stop.
 * No HID descriptor advertisement or native touchscreen routing is installed. */
uint32_t cp_event_service_begin(CP_EVENT_SERVICE*,CP_EVENT_IP6*,const CP_EVENT_SERVICE_CONFIG*);
uint32_t cp_event_service_step(CP_EVENT_SERVICE*,uint32_t now);
uint32_t cp_event_service_command(CP_EVENT_SERVICE*,const CP_BP_VALUE*,uint32_t now,uint32_t*sequence);
uint32_t cp_event_service_hid(CP_EVENT_SERVICE*,uint32_t uuid,const uint8_t*report,uint32_t bytes,uint32_t now,uint32_t*sequence);
uint32_t cp_event_service_night(CP_EVENT_SERVICE*,uint32_t night,uint32_t now,uint32_t*sequence);
void cp_event_service_stop(CP_EVENT_SERVICE*);
#endif
