/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_SERVICE_WORKER_H
#define CP_CE_SERVICE_WORKER_H
#include "ce-service-bus.h"
#include "ce-app-control.h"
typedef struct {
 CP_CE_SERVICE_BUS bus;CP_CE_APP_CONTROL publisher;void*thread;
 volatile uint32_t stop,started,finished;uint32_t result,session,ready,trusted;
} CP_CE_SERVICE_WORKER;
/* Resident publisher thread, separate from UI and per-device USB workers.
 * readiness/count come from caller-validated backend configuration. Start does
 * not register USB drivers, provision identity, authenticate or launch the UI.
 * Caller owns this context until join succeeds; never terminate the thread. */
uint32_t cp_ce_service_worker_start(CP_CE_SERVICE_WORKER*,uint32_t session,uint32_t ready,uint32_t trusted);
void cp_ce_service_worker_stop(CP_CE_SERVICE_WORKER*);
/* Nonblocking join: BUSY retains everything. On success writes worker result;
 * only a completely retired context may be started again. */
uint32_t cp_ce_service_worker_join(CP_CE_SERVICE_WORKER*,uint32_t*result);
#endif
