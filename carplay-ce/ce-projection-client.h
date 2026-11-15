/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_PROJECTION_CLIENT_H
#define CP_CE_PROJECTION_CLIENT_H
#include "projection-input.h"
typedef struct {
 void *mutex,*mapping;CP_PROJECTION_INPUT_SHARED*view;
 uint32_t session,epoch,revision,client,active,closing,locked,cancel_pending,leave_pending,abandoned;
 uint32_t submitted,cancellations,result;
} CP_CE_PROJECTION_CLIENT;
/* Initially zeroed, serialized window/worker owner. Open/map and final handle
 * cleanup belong to a worker or lifecycle path, not a render callback.
 * Message/refresh only try the named mutex (zero timeout); no files, crypto or
 * transport. A contended/dropped pointer event requests cancellation before
 * new input, and cancellation is retried by refresh. Visible windows refresh
 * at least every 250ms, including while idle, to maintain their 1s input lease.
 * Retain the object and call close until OK; failed release/unmap/handle close
 * retains ownership for retry. A stale mapping is never written on close.
 * Client token must be fresh per window/client lifetime. No automatic display
 * capability, video readiness or touchscreen capture is supplied here. */
uint32_t cp_ce_projection_open(CP_CE_PROJECTION_CLIENT*,uint32_t client,uint32_t now);
uint32_t cp_ce_projection_refresh(CP_CE_PROJECTION_CLIENT*,uint32_t now);
uint32_t cp_ce_projection_message(CP_CE_PROJECTION_CLIENT*,uint32_t message,uint32_t wparam,uint32_t lparam,uint32_t now);
uint32_t cp_ce_projection_close(CP_CE_PROJECTION_CLIENT*,uint32_t now);
#endif
