/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI timing.rs by Lasse Heitgres (https://github.com/f-io/LIVI). */
#ifndef CP_TIMING_H
#define CP_TIMING_H
#include <stdint.h>
enum {CP_TIME_OK,CP_TIME_WAIT,CP_TIME_INVALID,CP_TIME_STALE,CP_TIME_DEAD};
#define CP_TIME_PACKET 32u
typedef struct {
 uint64_t ntp,pending,delays[8],best_rtt;
 int64_t best_offset;
 uint32_t epoch,active,last_ms,pending_ms,waiting,synced,picks,index,samples,adjustments,remainder;
} CP_TIMING;
/* Serialized owner. NTP 32.32 wraps through the 2036 era; now is monotonic ms.
 * Seed with an owner-provided NTP anchor. Never changes the OS/system clock.
 * Two samples select the lowest RTT; an eight-sample minimum-delay window
 * filters later updates. Step above 128ms, otherwise slew by 1/8 (toward zero).
 * Poll at least once per 60s. Responses expire after 1s; a request cannot replace
 * an unexpired request. Peer address/port validation belongs to the UDP owner.
 * Buffer/context storage must be disjoint. Packet input/output may alias.
 * No IO, allocation, floating point, timer thread or exported media capability. */
uint32_t cp_timing_begin(CP_TIMING*,uint32_t epoch,uint32_t now,uint64_t ntp);
uint32_t cp_timing_now(CP_TIMING*,uint32_t epoch,uint32_t now,uint64_t*out);
uint32_t cp_timing_request(CP_TIMING*,uint32_t epoch,uint32_t now,uint8_t out[32]);
uint32_t cp_timing_packet(CP_TIMING*,uint32_t epoch,uint32_t now,const uint8_t*,uint32_t bytes,uint8_t out[32],uint32_t*out_bytes);
void cp_timing_stop(CP_TIMING*);
#endif
