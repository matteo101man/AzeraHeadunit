/* SPDX-License-Identifier: GPL-3.0-or-later
 * Single-owner IPv6 client of the NCM Ethernet mailbox. */
#ifndef CP_CE_IP6_NET_H
#define CP_CE_IP6_NET_H
#include "ce-net.h"
#include "ip6.h"
typedef struct{
 CP_NET_SHARED*shared;CPNH mutex;uint32_t epoch,active,generation,tx_frames,rx_frames,error;
 uint32_t rx_pending,tx_pending;uint32_t(*random)(void);uint8_t mac[6],rx[1516],tx[1516];
} CP_CE_IP6_NET;
/* Zeroed context; caller owns mapping/mutex through stop. Exclusive queue
 * consumer/producer: do not attach the NDIS IPv4 adapter to this same mailbox.
 * NCM worker owns online/heartbeat. This client owns the IPv6 backend. */
uint32_t cp_ce_ip6_net_bind(CP_CE_IP6_NET*,CP_NET_SHARED*,CPNH,uint32_t epoch,uint32_t(*random)(void));
uint32_t cp_ce_ip6_net_step(CP_CE_IP6_NET*,uint32_t now);
/* Terminal stop clears borrowed mapping/mutex references. Link-loss retirement
 * inside step keeps the binding for automatic fresh-backend recovery. */
void cp_ce_ip6_net_stop(CP_CE_IP6_NET*);
#endif
