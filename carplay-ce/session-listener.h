/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SESSION_LISTENER_H
#define CP_SESSION_LISTENER_H
#include "session-route.h"
#include "ip6.h"
typedef struct{
 uint32_t listener,slot,port;const uint32_t*lease;
 char device_id[96],public_key[256],source_version[64];
} CP_SESSION_LISTENER_CONFIG;
typedef struct{
 CP_CSM_IAP*bridge;CP_SESSION_CONTROL*session;CP_CSM_ROUTE route;
 const uint32_t*lease;uint32_t epoch,generation,listener,slot,active,opened;
 CP_SESSION_ENDPOINT endpoint;
} CP_SESSION_LISTENER;
/* One network/receiver owner, before any CSM traffic. Network must already be
 * active with preferred address. The lease changes before replacing that
 * network. All borrowed storage outlives stop. Config strings are copied.
 * Failure rolls back only resources acquired by this call. */
uint32_t cp_session_listener_open(CP_SESSION_LISTENER*,CP_CSM_IAP*,CP_SESSION_CONTROL*,uint32_t epoch,const CP_SESSION_LISTENER_CONFIG*);
/* Called by the same owner during its normal pump. Prepares only after the
 * phone's offer and auth readiness; checks retained listener slot and address.
 * No media protocol is handled here. Accepted connections remain in the
 * configured TCP slot for the owner's next layer. */
uint32_t cp_session_listener_step(CP_SESSION_LISTENER*);
/* Retires owned bridge/session and listener/accepted slot. A stale network
 * lease cannot close a replacement network's resources. */
void cp_session_listener_stop(CP_SESSION_LISTENER*);
#endif
