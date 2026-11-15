/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_PROJECTION_INPUT_H
#define CP_PROJECTION_INPUT_H
#include <stdint.h>
#define CP_PROJECTION_INPUT_MAP ((const uint16_t*)L"AzeraCarPlay.Input.v1")
#define CP_PROJECTION_INPUT_LOCK ((const uint16_t*)L"AzeraCarPlay.Input.Lock.v1")
#define CP_PROJECTION_INPUT_MAGIC 0x49505a41u
#define CP_PROJECTION_INPUT_VERSION 1u
#define CP_PROJECTION_INPUT_QUEUE 16u
enum {CP_PI_OK,CP_PI_WAIT,CP_PI_INVALID,CP_PI_STALE,CP_PI_LIMIT,CP_PI_TIMEOUT};
enum {CP_PI_DOWN=1,CP_PI_MOVE,CP_PI_UP};
typedef struct {uint32_t sequence,client,kind,x,y,at;} CP_PROJECTION_INPUT_EVENT;
typedef struct {
 uint32_t magic,version,bytes,session,epoch,revision,heartbeat,ready;
 uint32_t width,height,left,top,view_width,view_height;
 uint32_t client,next_sequence,last_sequence,last_result,write,read,cancel_serial,cancel_client;
 uint32_t client_heartbeat,reserved;CP_PROJECTION_INPUT_EVENT events[CP_PROJECTION_INPUT_QUEUE];
} CP_PROJECTION_INPUT_SHARED;
/* Public local IPC, no credentials/phone identities/pointers. Every access must
 * hold the named mutex; never perform backend or socket work under that mutex.
 * One UI client token per window lifetime. Claim refreshes its 1s lease;
 * a visible UI calls claim at least every 250ms, even without pointer input. UI may mutate only client, queue,
 * next_sequence and cancellation fields via these functions. Receiver owns
 * identity/readiness/geometry/ack fields and consumes a detached snapshot.
 * Identity uses fresh publisher session + USB epoch + surface revision.
 * Counters never wrap. At most sixteen pending input messages; full queue
 * discards unsent events and requests all-up. Cancel/leave have reserved words,
 * so a full ring never prevents release. The UI must retry cancellation if its
 * nonblocking mutex acquisition fails; a local UI lease is not authentication.
 * These functions do not publish a display/video capability or open projection. */
uint32_t cp_projection_input_valid(const CP_PROJECTION_INPUT_SHARED*,uint32_t now);
uint32_t cp_projection_input_claim(CP_PROJECTION_INPUT_SHARED*,uint32_t session,uint32_t epoch,uint32_t revision,uint32_t client,uint32_t now);
uint32_t cp_projection_input_submit(CP_PROJECTION_INPUT_SHARED*,uint32_t session,uint32_t epoch,uint32_t revision,uint32_t client,uint32_t kind,int32_t x,int32_t y,uint32_t now);
uint32_t cp_projection_input_cancel(CP_PROJECTION_INPUT_SHARED*,uint32_t session,uint32_t epoch,uint32_t revision,uint32_t client,uint32_t leave,uint32_t now);
#endif
