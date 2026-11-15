/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_CONTROL_H
#define CP_SCREEN_CONTROL_H
#include <stdint.h>
#define CP_SCREEN_CONTROL_MAGIC 0x53505a41u
#define CP_SCREEN_CONTROL_MAP ((const uint16_t*)L"AzeraCarPlay.Screen.v1")
#define CP_SCREEN_CONTROL_LOCK ((const uint16_t*)L"AzeraCarPlay.Screen.Lock.v1")
enum {CP_SC_OK,CP_SC_WAIT,CP_SC_INVALID,CP_SC_STALE,CP_SC_LIMIT,CP_SC_TIMEOUT,CP_SC_REJECTED,CP_SC_PENDING};
enum {CP_SC_BORROW=1,CP_SC_RETURN=2,CP_SC_TAKE=3,CP_SC_UNTAKE=4};
typedef struct {
 uint32_t magic,version,bytes,session,epoch,generation,heartbeat,ready;
 uint32_t known,entity,permanent,resource_revision;
 uint32_t last_sequence,last_result,last_cseq,last_status,last_operation;
 uint32_t command_sequence,command_operation,command_session,command_epoch,command_generation,command_at;
 uint32_t reserved[9];
} CP_SCREEN_CONTROL_SHARED;
typedef struct {uint32_t sequence,operation,session,epoch,generation,at;} CP_SCREEN_CONTROL_WORK;
/* Public local IPC only: no phone identity, credentials, pointers or backend.
 * Every mapping access holds the named mutex. One command slot and one pending
 * wire request; local sequence and publisher session never wrap/reuse. A UI
 * worker supplies the exact snapshot identity and retains an uncertain command
 * instead of retrying it under a new sequence. PENDING means queued, not granted.
 * ready is protocol availability, never display ownership. Only known/entity
 * from authenticated notifications describe ownership. A privileged CE process
 * can modify this mailbox; it is not a cryptographic security boundary. */
/* Operations 1/2 retain temporary borrow/return; 3/4 are permanent Take/Untake.
 * The 128-byte layout is unchanged; older consumers reject unknown operations. */
uint32_t cp_screen_control_valid(const CP_SCREEN_CONTROL_SHARED*,uint32_t now);
uint32_t cp_screen_control_submit(CP_SCREEN_CONTROL_SHARED*,uint32_t session,uint32_t epoch,uint32_t generation,uint32_t sequence,uint32_t operation,uint32_t now);
#endif
