/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_STREAM_IP6_H
#define CP_SCREEN_STREAM_IP6_H
#include "screen-stream.h"
#include "ip6.h"
#define CP_SCREEN_DEAD 8u
typedef struct {
 const uint32_t*lease;uint32_t epoch,generation,slot,active,owned,error,closing,deadline,rx_bytes,rx_offset,records,frames,configs,last_token;
 uint64_t received;CP_SCREEN_STREAM protocol;uint8_t rx[4096];
} CP_SCREEN_IP6;
/* Serialized network/consumer thread, accepted connection only. The higher
 * owner reserves the stream ID/key, owns the listener and increments the lease
 * before TCP-slot reuse. Lease memory and caller buffers live through stop.
 * Output is borrowed until consume or terminal retirement. A decoder doing
 * asynchronous/DMA reads must finish/cancel them before the owner stops here.
 * No RTSP setup, capability advertisement or decoder is installed by begin. */
uint32_t cp_screen_ip6_begin(CP_SCREEN_IP6*,uint32_t epoch,uint32_t slot,const uint32_t*lease,const uint8_t key[32],uint8_t*body,uint8_t*plain,uint32_t capacity);
/* At most four IO/parser passes. OK means retained output; WAIT means live.
 * A ready output stops further TCP reads until its matching consume. CLOSED
 * means clean EOF and TCP close; all other terminal codes erase retained data. */
uint32_t cp_screen_ip6_step(CP_SCREEN_IP6*,uint32_t now);
uint32_t cp_screen_ip6_output(CP_SCREEN_IP6*,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_screen_ip6_consume(CP_SCREEN_IP6*,uint32_t token,uint32_t now);
void cp_screen_ip6_stop(CP_SCREEN_IP6*);
#endif
