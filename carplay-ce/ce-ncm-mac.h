/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_CE_NCM_MAC_H
#define CP_CE_NCM_MAC_H
#include "ce-io.h"
#include "ncm-discovery.h"
#include "ncm-link.h"
typedef struct{uint32_t language,requests,io_result,direct;uint8_t mac[6];} CP_CE_NCM_MAC;
/* Caller owns/serializes the discovered live device. Read advertised language
 * table and MAC string, or GET_NET_ADDRESS only when string index0 and the
 * function explicitly supports that request. No invented address or writes.
 * Failure publishes no MAC/language. Output and other objects disjoint. */
uint32_t cp_ce_ncm_read_mac(CP_CE_IO*,const CP_NCM_FUNCTION*,CP_CE_NCM_MAC*,uint32_t timeout);
#endif
