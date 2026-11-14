/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_CE_NCM_DISCOVERY_H
#define CP_CE_NCM_DISCOVERY_H
#include "ce-io.h"
#include "ce-cache.h"
#include "ncm-discovery.h"
typedef struct{uint32_t vid,pid,release,configuration,control_hint,alt_hint;} CP_CE_NCM_ID;
typedef struct{
 CP_NCM_FUNCTION function;CP_CE_BULK_PAIR bulk;
 uint32_t configuration_index,configuration_value,io_result,control_requests,native_cache_checked;
} CP_CE_NCM_DISCOVERY;
/* Caller owns the live device/module and serializes the entire call. Uses the
 * bound original CE GetDeviceInfo/FindInterface/control APIs; no raw pointer
 * supplied by a phone is dereferenced. Scan at most8 configuration headers,
 * read only the active matching full descriptor (<=4096), discover the union,
 * then cross-check control/notify and data/bulk descriptors in the native cache.
 * No activation or configuration write occurs. Failure clears all metadata;
 * only io_result/control_requests diagnostics may remain. Objects disjoint. */
uint32_t cp_ce_ncm_discover(CP_CE_IO*,const CP_CE_NCM_ID*,CP_CE_NCM_DISCOVERY*,uint32_t timeout);
#endif
