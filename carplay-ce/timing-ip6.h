/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_TIMING_IP6_H
#define CP_TIMING_IP6_H
#include "timing.h"
#include "ip6.h"
typedef struct {
 uint32_t slot,local_port,peer_port;const uint32_t*lease;uint8_t peer[16];
} CP_TIMING_IP6_CONFIG;
typedef struct {
 CP_TIMING clock;CP_TIMING_IP6_CONFIG config;
 uint32_t epoch,generation,active,owned,committed,deadline,next_request,queued,queued_at,queued_port,queued_request,error;
 uint32_t received,sent,dropped,expired,requests,replies;
 uint8_t rx[1452],tx[32];
} CP_TIMING_IP6;
/* Initially zeroed context, one serialized network/control owner. Config is
 * copied; lease remains valid/disjoint through stop. Peer must come from the
 * authenticated control session, never from a datagram. Zero peer_port allows
 * request answering from that peer only, without outbound synchronization.
 * Begin reserves UDP; commit enables traffic after the complete SETUP reply.
 * Uncommitted reservations expire after 10s. One bounded pending send retries
 * for 1s, then discards stale timestamps. Step often; no allocation/OS socket.
 * Stop erases clock/packet/peer state and releases only its own generation.
 * No listener, RTSP binding, initial feature advertisement or system-clock IO. */
uint32_t cp_timing_ip6_begin(CP_TIMING_IP6*,uint32_t epoch,const CP_TIMING_IP6_CONFIG*,uint32_t now,uint64_t ntp);
uint32_t cp_timing_ip6_commit(CP_TIMING_IP6*,uint32_t epoch,uint32_t now);
uint32_t cp_timing_ip6_step(CP_TIMING_IP6*,uint32_t now);
void cp_timing_ip6_stop(CP_TIMING_IP6*);
#endif
