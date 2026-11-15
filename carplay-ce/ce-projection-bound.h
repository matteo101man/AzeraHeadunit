/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_PROJECTION_BOUND_H
#define CP_CE_PROJECTION_BOUND_H
#include "ce-projection-client.h"
typedef struct {uint32_t session,epoch,revision,width,height;int32_t left,top;uint32_t view_width,view_height;} CP_CE_PROJECTION_MATCH;
/* Match the rendered frame identity AND geometry before claiming input.
 * Nonblocking; WAIT may retain cleanup ownership, so close before retrying.
 * No writes to mismatched/stale/abandoned mappings, including during cleanup.
 * A fresh client token remains the caller's responsibility. */
uint32_t cp_ce_projection_open_bound(CP_CE_PROJECTION_CLIENT*,uint32_t client,const CP_CE_PROJECTION_MATCH*,uint32_t now);
/* Bound message/refresh validate geometry under the SAME IPC lock used for
 * submission/claim. A replaced or malformed viewport is never mutated. */
uint32_t cp_ce_projection_bound_message(CP_CE_PROJECTION_CLIENT*,const CP_CE_PROJECTION_MATCH*,uint32_t message,uint32_t wparam,uint32_t lparam,uint32_t now);
uint32_t cp_ce_projection_bound_refresh(CP_CE_PROJECTION_CLIENT*,const CP_CE_PROJECTION_MATCH*,uint32_t now);
#endif
