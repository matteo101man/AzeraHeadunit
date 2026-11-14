/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Owned CE NCM framing to NDIS mailbox bridge. See LICENSE/NOTICE. */
#ifndef CP_CE_NET_NCM_H
#define CP_CE_NET_NCM_H
#include "ce-net.h"
#include "ce-io.h"
#include "ncm.h"
enum{CP_NET_OK,CP_NET_WAIT,CP_NET_INVALID,CP_NET_IO,CP_NET_STALE};
typedef struct{
 CPNH mapping,mutex,event;CP_NET_SHARED*shared;CP_CE_IO*io;CP_NCM_PARAMS parameters;
 uint32_t epoch,sequence,rx_index,tx_frames,rx_frames,timeouts,error,last_io,opened;
 CP_NTB_VIEW view;uint8_t frame[1516],tx[32768],rx[32768];
} CP_CE_NET_NCM;
/* Single owner thread; initially zeroed bridge. io must already be negotiated/opened.
 * Current adapter requires 1514-byte Ethernet frames (1500-byte IP MTU).
 * The caller owns
 * both io and bridge storage through retirement. Does not close USB handles. */
uint32_t cp_ce_net_ncm_open(CP_CE_NET_NCM*,CP_CE_IO*,const CP_NCM_PARAMS*,const uint8_t mac[6],uint32_t epoch,int online);
uint32_t cp_ce_net_ncm_link(CP_CE_NET_NCM*,int online);
uint32_t cp_ce_net_ncm_step(CP_CE_NET_NCM*,uint32_t read_timeout,uint32_t write_timeout);
void cp_ce_net_ncm_close(CP_CE_NET_NCM*);
#endif
