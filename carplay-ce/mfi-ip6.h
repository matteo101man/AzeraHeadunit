/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_MFI_IP6_H
#define CP_MFI_IP6_H
#include "mfi-client.h"
#include "ip6.h"
typedef struct{uint32_t slot,owned,generation;const uint32_t*lease;uint8_t peer[16];uint16_t port;} CP_MFI_IP6;
/* Explicit peer/port; exclusive TCP slot in this one-owner IPv6 backend.
 * Lease storage outlives the adapter. Owner advances its nonzero generation
 * before resetting/replacing the backend and binds a fresh adapter afterward. */
uint32_t cp_mfi_ip6_transport(CP_MFI_IP6*,uint32_t slot,const uint8_t peer[16],uint16_t port,const uint32_t*lease,CP_MFI_TRANSPORT*);
#endif
