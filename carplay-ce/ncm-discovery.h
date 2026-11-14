/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_NCM_DISCOVERY_H
#define CP_NCM_DISCOVERY_H
#include <stdint.h>
enum{CP_FIND_OK=0,CP_FIND_INVALID=1,CP_FIND_UNSUPPORTED=2,CP_FIND_MISSING=3,CP_FIND_AMBIGUOUS=4,CP_FIND_IO=5};
#define CP_NCM_ANY 0xffffffffu
typedef struct{
 uint32_t control,data,alt,capabilities,frame_max,mac_string,control_protocol,data_protocol;
 uint8_t notify[7],in[7],out[7];
} CP_NCM_FUNCTION;
/* A complete, owned configuration descriptor, at most4096 bytes /64 interface
 * alternates. Validate lengths/counts, duplicate interfaces/endpoints, CDC
 * header/union/Ethernet/NCM descriptors and the union's actual data interface.
 * Hints are exact byte values or CP_NCM_ANY; ambiguity never selects by order.
 * Endpoints/metadata are copied. Input/output must be disjoint valid objects.
 * Output clears on every failure; no I/O or activation occurs here. */
uint32_t cp_ncm_find(const uint8_t*,uint32_t,uint32_t configuration,
 uint32_t control_hint,uint32_t alt_hint,CP_NCM_FUNCTION*);
#endif
