/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_APP_CONTROL_H
#define CP_CE_APP_CONTROL_H
#include "app-control.h"
typedef struct {void*mapping,*mutex;CP_APP_SHARED*shared;uint32_t session,active,error,locked;} CP_CE_APP_CONTROL;
/* One receiver worker; all waits are zero-time. Fresh publisher session.
 * Close retains failed handles/views for cooperative retry. Never free this
 * context while close is pending. UI clients read/submit using the same mutex;
 * neither side performs USB, crypto or persistence under that mutex. */
uint32_t cp_ce_app_open(CP_CE_APP_CONTROL*,CP_APP_CONTROL*,uint32_t now);
uint32_t cp_ce_app_poll(CP_CE_APP_CONTROL*,CP_APP_CONTROL*,uint32_t now);
uint32_t cp_ce_app_close(CP_CE_APP_CONTROL*);
#endif
