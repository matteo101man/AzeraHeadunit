/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * CE negotiation/layout extension; see LICENSE and NOTICE. */
#ifndef CP_NCM_H
#define CP_NCM_H
#include "ntb.h"
enum{CP_NCM_OK=0,CP_NCM_INVALID=1,CP_NCM_UNSUPPORTED=2,CP_NCM_LIMIT=3,CP_NCM_IO=4};
typedef struct{
 uint32_t formats,rx_max,tx_max,rx_divisor,rx_remainder,rx_alignment;
 uint32_t tx_divisor,tx_remainder,tx_alignment,frame_max,max_tx_datagrams;
} CP_NCM_PARAMS;
/* Parse the complete 28-byte GET_NTB_PARAMETERS reply. RX prefers 16KiB and
 * can grow to 32KiB for layout requirements; TX caps at 32KiB. Both stay within
 * owned CE buffers. frame_max is validated descriptor
 * wMaxSegmentSize (Ethernet header included). No silent malformed-value repair.
 * Outputs and input objects must be disjoint. Output clears on failure. */
uint32_t cp_ncm_parameters(const uint8_t*,uint32_t,uint32_t frame_max,CP_NCM_PARAMS*);
/* One NTB16 Ethernet frame. NDP and IP-payload alignment follow negotiation;
 * the 14-byte Ethernet header precedes the aligned payload. Includes optional
 * upstream-compatible one-byte short padding if it fits the negotiated limit.
 * Caller serializes sequence advancement and retains buffers through USB IO.
 * No output bytes change on failure; written becomes zero. Objects disjoint. */
uint32_t cp_ncm_build(const CP_NCM_PARAMS*,const uint8_t*,uint32_t,uint32_t,
 uint8_t*,uint32_t,uint32_t*);
/* Validate complete received NTB16 plus negotiated sizes/alignment and maximum
 * Ethernet frame. Output borrows input storage and clears on any failure. */
uint32_t cp_ncm_parse(const CP_NCM_PARAMS*,const uint8_t*,uint32_t,CP_NTB_VIEW*);
#endif
