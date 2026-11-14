/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_NCM_LINK_H
#define CP_NCM_LINK_H
#include <stdint.h>
enum{CP_LINK_OK=0,CP_LINK_INVALID=1,CP_LINK_PARTIAL=2,CP_LINK_IGNORED=3,CP_LINK_STALE=4,CP_LINK_IO=5,CP_LINK_MISSING=6};
uint32_t cp_ncm_mac_bytes(const uint8_t*,uint32_t,uint8_t out[6]);
/* Complete USB STRING descriptors. Prefer advertised0409, otherwise the first
 * language. MAC accepts12 ASCII hex UTF16LE characters and one optional NUL.
 * Refuse zero/multicast MACs; outputs clear on error. Objects disjoint. */
uint32_t cp_ncm_language(const uint8_t*,uint32_t,uint32_t*);
uint32_t cp_ncm_mac_string(const uint8_t*,uint32_t,uint8_t out[6]);
typedef struct{
 uint32_t control,epoch,have,need,partial_start,link_known,connected,speed_known;
 uint32_t down_bps,up_bps,events,ignored,errors;uint8_t bytes[16];
} CP_NCM_LINK;
uint32_t cp_ncm_link_reset(CP_NCM_LINK*,uint32_t control,uint32_t epoch);
/* Feed interrupt bytes in order. Match epoch/interface; assemble headers and
 * speed payloads across packets. A whole call publishes only if all its bytes
 * are valid. Malformed reports clear known status, never fabricate disconnect.
 * Unknown notifications up to8 payload bytes are drained/ignored. n<=1024.
 * No packet timeout implies link-down: notifications report changes only.
 * Tick expires incomplete messages after1000ms, including tick-count wrap.
 * Owner resets on device removal. Input and state must be disjoint. */
uint32_t cp_ncm_link_feed(CP_NCM_LINK*,uint32_t epoch,const uint8_t*,uint32_t,uint32_t now);
uint32_t cp_ncm_link_tick(CP_NCM_LINK*,uint32_t epoch,uint32_t now);
#endif
