/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_APP_CONTROL_H
#define CP_APP_CONTROL_H
#include <stdint.h>
#define CP_APP_MAGIC 0x43505a41u
#define CP_APP_VERSION 1u
#define CP_APP_WINDOW_MS 60000u
#define CP_APP_RATE_MS 300000u
#define CP_APP_MAP ((const uint16_t*)L"AzeraCarPlay.Control.v1")
#define CP_APP_LOCK ((const uint16_t*)L"AzeraCarPlay.Control.Lock.v1")
enum {CP_APP_OK,CP_APP_INVALID,CP_APP_STALE,CP_APP_BUSY,CP_APP_LIMIT,CP_APP_NOT_READY};
enum {CP_APP_OPEN=1,CP_APP_CANCEL=2};
enum {CP_APP_OFFLINE,CP_APP_WAITING,CP_APP_ENROLLING,CP_APP_VERIFYING,CP_APP_VERIFIED,CP_APP_ERROR};
/* Shared public control plane. No seeds, codes, controller IDs or keys.
 * All access under its named mutex; backend work NEVER while holding it.
 * Producer owns fields except the five command words. Sequence values never
 * wrap. A pending command is not retried after timeout with a new sequence.
 * Session/revision bracket requests and snapshots; heartbeat is CE tick time.
 * This is local owner IPC, not a cryptographic boundary against privileged CE
 * processes. Only this replacement's managed receiver may publish readiness. */
typedef struct {
 uint32_t magic,version,bytes,session,revision,heartbeat,state,window_until;
 uint32_t trusted,usb_epoch,error,busy,last_sequence,last_result;
 uint32_t command_sequence,command_operation,command_revision,command_argument,command_session;
 uint32_t attempts,capable,reserved[11];
} CP_APP_SHARED;
typedef struct {
 uint32_t session,revision,window_until,rate_started,attempts,rate_active,last_sequence,last_result;
 uint32_t state,trusted,usb_epoch,error,busy,capable;
} CP_APP_CONTROL;
/* Serialized receiver worker. Session must be fresh/nonzero for each publisher
 * lifetime. Retain the policy across USB reconnects; do not reset its rate
 * budget by unplugging a phone. Restore commands only in this owner thread. */
uint32_t cp_app_begin(CP_APP_CONTROL*,uint32_t session,uint32_t now);
/* New publisher generation without resetting the reconnect-spanning budget. */
uint32_t cp_app_rebind(CP_APP_CONTROL*,uint32_t session,uint32_t now);
void cp_app_update(CP_APP_CONTROL*,uint32_t state,uint32_t trusted,uint32_t usb_epoch,uint32_t error,uint32_t busy,uint32_t capable);
uint32_t cp_app_request(CP_APP_CONTROL*,uint32_t session,uint32_t revision,uint32_t sequence,uint32_t operation,uint32_t argument,uint32_t now);
/* Consume once when opening enrollment on a selected new connection. This
 * closes the window before returning success; crypto/USB/file work follows
 * outside the policy/mapping lock. Unknown phone alone cannot open a window. */
uint32_t cp_app_take_enrollment(CP_APP_CONTROL*,uint32_t now);
void cp_app_tick(CP_APP_CONTROL*,uint32_t now);
void cp_app_publish(const CP_APP_CONTROL*,CP_APP_SHARED*,uint32_t now);
/* A server polls under its IPC mutex. Processes at most one queued command,
 * clears its words, preserves last acknowledgement, then publishes. */
uint32_t cp_app_poll(CP_APP_CONTROL*,CP_APP_SHARED*,uint32_t now);
uint32_t cp_app_snapshot_valid(const CP_APP_SHARED*,uint32_t now);
uint32_t cp_app_submit(CP_APP_SHARED*,uint32_t session,uint32_t revision,uint32_t sequence,uint32_t operation,uint32_t now);
void cp_app_stop(CP_APP_CONTROL*);
#endif
