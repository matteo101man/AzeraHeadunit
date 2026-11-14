/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_CSM_IAP_H
#define CP_CSM_IAP_H
#include "iap-link.h"
#include "csm-control.h"

#define CP_CSM_ROUTE_PASS 256u
/* Optional serialized control-session extension. PASS routes an incoming frame
 * to the base authentication/identification handler. Message/output WAIT
 * retains input/output. check/sent require OK; errors are terminal.
 * Caller owns immutable route
 * registration and context until bridge stop. No detach while active. */
typedef struct{
 void*context;CP_CONTROL*control;uint32_t epoch;
 uint32_t(*check)(void*,uint32_t);
 uint32_t(*message)(void*,uint32_t,const uint8_t*,uint32_t,uint32_t);
 uint32_t(*output)(void*,uint8_t*,uint32_t,uint32_t*,uint32_t*);
 uint32_t(*sent)(void*,uint32_t,uint32_t);
 void(*stop)(void*,uint32_t);
} CP_CSM_ROUTE;
typedef struct{
 CP_IAP_LINK*link;CP_CONTROL*control;CP_CSM_STREAM stream;
 uint32_t epoch,active,error,input_size,input_offset,input_session,have_input;
 uint32_t message_size,have_message,tx_size,tx_offset,tx_token;
 uint32_t control_messages,control_bytes,sent_messages,sent_bytes,sent_fragments,other_events,input_fragments;
 uint8_t input[CP_IAP_DATA],message[CP_CSM_MAX],tx[CP_CSM_MAX];
 const CP_CSM_ROUTE*route;uint32_t tx_owner;
} CP_CSM_IAP;
/* Single owner; zeroed adapter and matching active control/NORMAL link.
 * CE USB adapter independently drives link timers and IO. All borrowed storage
 * and device/module ownership outlive stop and USB retirement. */
uint32_t cp_csm_iap_start(CP_CSM_IAP*,CP_IAP_LINK*,CP_CONTROL*,uint32_t epoch);
/* Bind once before traffic starts; base output takes priority when idle.
 * A selected frame retains its producer until all fragments are queued. */
uint32_t cp_csm_iap_bind(CP_CSM_IAP*,const CP_CSM_ROUTE*);
uint32_t cp_csm_iap_step(CP_CSM_IAP*,uint32_t now);
/* Other sessions remain copied and ordered, including empty events. While one
 * is unclaimed, subsequent input waits; control output may continue draining. */
uint32_t cp_csm_iap_other(CP_CSM_IAP*,uint8_t*session,uint8_t*,uint32_t capacity,uint32_t*bytes);
/* Retires this epoch's control jobs, stream and reliable link, clears pending
 * data/references. Does not close USB handles. Never stops a replacement epoch. */
void cp_csm_iap_stop(CP_CSM_IAP*);
#endif
