/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_CONTROL_OWNER_H
#define CP_SCREEN_CONTROL_OWNER_H
#include "screen-control.h"
#include "screen-transfer.h"
#include "screen-permanent.h"
typedef struct {
 CP_SCREEN_RESOURCE*resource;
 uint32_t session,epoch,generation,active,ready,known,entity,permanent,resource_revision;
 uint32_t last_sequence,last_result,last_cseq,last_status,last_operation;
} CP_SCREEN_CONTROL_OWNER;
/* Serialized receiver worker; initially zeroed, resource retained through stop.
 * refresh/apply/response run OUTSIDE the mapping mutex; publish/take/ack inside.
 * take detaches an immutable work item. apply may WAIT on event backpressure;
 * retry that SAME item for at most its 1500ms local age. ack clears only that
 * exact slot and publishes owner state. Once queued, never retransmit: final
 * response correlation belongs to the existing event ledger's 8s deadline.
 * Call response from the paired event callback, refresh after every service
 * step and before publishing. A 200 is only acknowledgment, not ownership.
 * Borrow/return use receiver-owned borrowID AzeraNativeUI. Permanent Take and
 * Untake carry no borrow ID; Take uses explicit user priority/constraints.
 * Stop before freeing resource, invalidate the owned mapping under its mutex.
 * No automatic startup negotiation, OS handles or app navigation here. */
uint32_t cp_screen_control_begin(CP_SCREEN_CONTROL_OWNER*,CP_SCREEN_RESOURCE*,uint32_t session);
uint32_t cp_screen_control_refresh(CP_SCREEN_CONTROL_OWNER*);
uint32_t cp_screen_control_publish(const CP_SCREEN_CONTROL_OWNER*,CP_SCREEN_CONTROL_SHARED*,uint32_t now);
uint32_t cp_screen_control_take(const CP_SCREEN_CONTROL_OWNER*,const CP_SCREEN_CONTROL_SHARED*,CP_SCREEN_CONTROL_WORK*,uint32_t now);
uint32_t cp_screen_control_apply(CP_SCREEN_CONTROL_OWNER*,const CP_SCREEN_CONTROL_WORK*,uint32_t now);
uint32_t cp_screen_control_ack(const CP_SCREEN_CONTROL_OWNER*,CP_SCREEN_CONTROL_SHARED*,const CP_SCREEN_CONTROL_WORK*,uint32_t result,uint32_t now);
uint32_t cp_screen_control_response(CP_SCREEN_CONTROL_OWNER*,uint32_t epoch,uint32_t cseq,uint32_t status);
void cp_screen_control_stop(CP_SCREEN_CONTROL_OWNER*);
#endif
