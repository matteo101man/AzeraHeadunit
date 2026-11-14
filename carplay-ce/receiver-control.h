/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_RECEIVER_CONTROL_H
#define CP_RECEIVER_CONTROL_H
#include "ce-iap.h"
#include "csm-iap.h"
#include "mfi-control.h"
typedef struct{CP_CE_IAP*usb;CP_CSM_IAP*csm;CP_MFI_CONTROL*provider;void*network;uint32_t(*pump)(void*,uint32_t);uint32_t epoch,active,error,steps,network_calls,last_network,last_usb,last_csm,last_provider;} CP_RECEIVER_CONTROL;
/* All children already bound/negotiated, same link/control/epoch, one owner.
 * Network pump is nonblocking and returns CSM OK/WAIT or terminal error.
 * It retains its mapping/backend generation lease through ordered retirement. */
uint32_t cp_receiver_control_start(CP_RECEIVER_CONTROL*,CP_CE_IAP*,CP_CSM_IAP*,CP_MFI_CONTROL*,void*network,uint32_t(*pump)(void*,uint32_t),uint32_t epoch);
uint32_t cp_receiver_control_step(CP_RECEIVER_CONTROL*,uint32_t now,uint32_t read_timeout,uint32_t write_timeout);
/* Provider -> CSM/link -> CE adapter. Clears references, affects only matching
 * epochs, never closes USB handles or stops/replaces the network backend.
 * Owner subsequently closes/reaps IO while handles are valid and retires net. */
void cp_receiver_control_stop(CP_RECEIVER_CONTROL*);
#endif
