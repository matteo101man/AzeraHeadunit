/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SERVICE_RECEIVER_H
#define CP_SERVICE_RECEIVER_H
#include "ce-service-bus.h"
#include "control-channel.h"
typedef struct {CP_CE_SERVICE_BUS bus;uint32_t epoch,active,state,trusted,error,busy,channels;} CP_SERVICE_BACKEND;
typedef struct {CP_SERVICE_BACKEND*backend;CP_CONTROL_CHANNEL*channel;CP_SETUP_CONFIG setup;uint32_t session,epoch,active;} CP_SERVICE_CHANNEL;
/* Serialized USB worker. Claim before negotiation; touch during negotiation
 * and between bounded IO steps. No crypto/USB/store calls while the bus gate
 * is held. Each context owns its client mapping/handles, never the publisher. */
uint32_t cp_service_backend_open(CP_SERVICE_BACKEND*,uint32_t epoch,uint32_t trusted,uint32_t now);
/* Activate an already joined generation after immutable configuration/store loading. */
uint32_t cp_service_backend_activate(CP_SERVICE_BACKEND*,uint32_t epoch,uint32_t trusted,uint32_t now);
uint32_t cp_service_backend_touch(CP_SERVICE_BACKEND*,uint32_t now);
/* Call only AFTER the USB owner has joined the worker and retired all device
 * callbacks/IO handles. Refuses a live borrowed channel. BUSY retains handles.
 * A lost service generation closes only this client's resources. */
uint32_t cp_service_backend_retire(CP_SERVICE_BACKEND*,uint32_t now);
uint32_t cp_service_channel_bind(CP_SERVICE_CHANNEL*,CP_SERVICE_BACKEND*,CP_CONTROL_CHANNEL*,const CP_SETUP_CONFIG*);
uint32_t cp_service_channel_sync(CP_SERVICE_CHANNEL*,uint32_t trusted,uint32_t now);
uint32_t cp_service_channel_stop(CP_SERVICE_CHANNEL*);
#endif
