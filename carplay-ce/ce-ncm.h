/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_CE_NCM_H
#define CP_CE_NCM_H
#include "ce-io.h"
#include "ncm.h"
typedef struct{uint32_t control,data,alt,capabilities,frame_max;} CP_CE_NCM_PLAN;
enum{CP_NCM_ALT_ZERO=1,CP_NCM_PARAMETERS,CP_NCM_CRC,CP_NCM_FORMAT,CP_NCM_INPUT_SIZE,CP_NCM_ALT_DATA,CP_NCM_FILTER,CP_NCM_READY};
typedef struct{CP_NCM_PARAMS parameters;uint32_t stage,io_result,ready,requires_retire;} CP_CE_NCM_STATE;
/* Caller owns/serializes the whole live USB device and validates the NCM union,
 * functional descriptors, interfaces, endpoints and capabilities beforehand.
 * No pipes may be open. Keep objects disjoint and supply fresh zeroed state.
 * This is one-shot: a failure never retries a control write or rolls back an
 * ambiguous device state. Owner must retire/recover before another attempt.
 * Successful ready means USB negotiation only, not network/IP/CarPlay ready.
 * Optional CRC/filter requests use capability bits; format is sent only when
 * NTB32 is also offered. Input size is the NCM 1.0 four-byte form. */
uint32_t cp_ce_ncm_configure(CP_CE_IO*,const CP_CE_NCM_PLAN*,CP_CE_NCM_STATE*,uint32_t timeout);
#endif
