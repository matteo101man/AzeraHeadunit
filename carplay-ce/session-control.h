/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). */
#ifndef CP_SESSION_CONTROL_H
#define CP_SESSION_CONTROL_H
#include "session-wire.h"
#include "csm-control.h"
typedef struct{
 char address[64],device_id[96],public_key[256],source_version[64];
 uint32_t port,listener_generation;
} CP_SESSION_ENDPOINT;
typedef struct{
 CP_CONTROL*control;uint32_t epoch,active,error,offered,queued,leased,sent,next_token,token,generation;
 CP_CSM_BUILD output;
} CP_SESSION_CONTROL;
/* Single serialized owner. Borrowed control outlives stop; only init retired
 * storage, with a new epoch on reconnect. No OS handles or automatic retries. */
uint32_t cp_session_control_start(CP_SESSION_CONTROL*,CP_CONTROL*,uint32_t epoch);
/* WAIT is normal before auth completes. Any other failure requires enclosing
 * transport retirement, including while a fragmented output is retained. */
uint32_t cp_session_control_tick(CP_SESSION_CONTROL*,uint32_t epoch);
/* Feed only 4300/4E0D/4E0E frames. WAIT means not consumed. Unavailable offers
 * revoke a queued start; if leased or committed this is terminal and the owner must
 * retire the enclosing reliable link. No frame implies projection is running. */
uint32_t cp_session_control_message(CP_SESSION_CONTROL*,uint32_t epoch,const uint8_t*,uint32_t);
/* Owner calls only after listener is bound on the current device's USB network
 * interface. Strings are copied into output, not borrowed. Generation scopes
 * a listener lease. This does not bind/validate the actual OS endpoint. */
uint32_t cp_session_control_prepare(CP_SESSION_CONTROL*,uint32_t epoch,const CP_SESSION_ENDPOINT*);
uint32_t cp_session_control_output(CP_SESSION_CONTROL*,uint8_t*,uint32_t capacity,uint32_t*bytes,uint32_t*token);
uint32_t cp_session_control_sent(CP_SESSION_CONTROL*,uint32_t epoch,uint32_t token,uint32_t listener_generation);
/* Call on endpoint loss, link removal, or auth retirement. Output, tokens and
 * borrowed control are cleared. Stop the enclosing link if any bytes escaped. */
void cp_session_control_stop(CP_SESSION_CONTROL*);
#endif
