/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_MFI_CONTROL_H
#define CP_MFI_CONTROL_H
#include "mfi-client.h"
#include "csm-control.h"
typedef struct{CP_CONTROL*control;CP_MFI_CLIENT*client;CP_CTRL_JOB job;uint32_t epoch,active,error,last_mfi,started,ready,bytes,submitted,completed;uint8_t response[CP_MFI_MAX];} CP_MFI_CONTROL;
/* Serialized with CSM/link and network owner. Matching active control and idle,
 * bound provider client. Endpoint/IPv6 lease are configured by that owner. */
uint32_t cp_mfi_control_start(CP_MFI_CONTROL*,CP_CONTROL*,CP_MFI_CLIENT*,uint32_t epoch);
uint32_t cp_mfi_control_step(CP_MFI_CONTROL*,uint32_t now);
/* Terminal retirement of matching epochs; never mutates replacement contexts.
 * Owner retires provider before resetting its network backend/lease. */
void cp_mfi_control_stop(CP_MFI_CONTROL*);
#endif
