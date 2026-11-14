/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_APP_CHANNEL_H
#define CP_APP_CHANNEL_H
#include "app-control.h"
#include "control-channel.h"
typedef struct {
 CP_APP_CONTROL*policy;CP_CONTROL_CHANNEL*channel;CP_SETUP_CONFIG setup;
 uint32_t session,epoch,active;
} CP_APP_CHANNEL;
/* Single receiver worker; no IPC locks held while calling these functions.
 * Setup storage/callbacks must survive channel stop. Policy is retained across
 * reconnects; bind only after rebind to a fresh publisher session/USB epoch.
 * The borrowed hook must be stopped AFTER the channel has retired it. */
uint32_t cp_app_channel_bind(CP_APP_CHANNEL*,CP_APP_CONTROL*,CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_SETUP_CONFIG*);
uint32_t cp_app_channel_sync(CP_APP_CHANNEL*,uint32_t trusted,uint32_t now);
uint32_t cp_app_channel_stop(CP_APP_CHANNEL*);
#endif
