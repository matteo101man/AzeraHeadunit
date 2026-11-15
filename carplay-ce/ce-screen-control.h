/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_SCREEN_CONTROL_H
#define CP_CE_SCREEN_CONTROL_H
#include "screen-control-owner.h"
typedef struct {
 void*mutex,*mapping;CP_SCREEN_CONTROL_SHARED*view;CP_SCREEN_CONTROL_WORK work;
 uint32_t session,epoch,generation,active,locked,pending,applied,result,closing;
} CP_CE_SCREEN_CONTROL;
/* Serialized receiver worker, never render/UI thread. Zero initially. Retain
 * context across WAIT and failed cleanup; open failures require close retry.
 * poll detaches under a nonblocking mutex, queues transport OUTSIDE it, then
 * acknowledges under the mutex. Failed lock release defers all backend work.
 * Abandoned/replacement maps return STALE; caller withdraws/closes. close never
 * alters a foreign identity or stops the protocol owner. Owner must outlive it.
 * Service ownership-loss touch cancellation BEFORE poll, so an eager UI return
 * cannot overtake the ordered all-up report on the same event transport.
 * No implicit opening, startup/RECORD negotiation or shipping enablement. */
uint32_t cp_ce_screen_control_open(CP_CE_SCREEN_CONTROL*,CP_SCREEN_CONTROL_OWNER*,uint32_t now);
uint32_t cp_ce_screen_control_poll(CP_CE_SCREEN_CONTROL*,CP_SCREEN_CONTROL_OWNER*,uint32_t now);
/* Refresh ownership/heartbeat without taking or applying navigation work while
 * a caller is draining input. Existing command timestamps are never renewed. */
uint32_t cp_ce_screen_control_beat(CP_CE_SCREEN_CONTROL*,CP_SCREEN_CONTROL_OWNER*,uint32_t now);
uint32_t cp_ce_screen_control_close(CP_CE_SCREEN_CONTROL*);
#endif
