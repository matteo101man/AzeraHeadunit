/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CONTROL_CHANNEL_IP6_H
#define CP_CONTROL_CHANNEL_IP6_H
#include "control-channel.h"
#include "ip6.h"
#define CP_CHANNEL_DEAD 8u
typedef struct {
 const uint32_t*lease;uint32_t epoch,generation,slot,active,owned,error,closing,deadline,rx_bytes,rx_offset,received,sent,requests,responses,last_token,upgrades,enrollments;
 CP_CONTROL_CHANNEL protocol;uint8_t rx[1024];
} CP_CHANNEL_IP6;
/* Single network thread, accepted TCP connection only. Listener and USB device
 * belong to their higher-level owners. Increment lease before backend/slot reuse
 * and stop this owner before another layer closes/reuses the connection. Config
 * copied by protocol begin; callback/user lifetimes follow control-channel.h. */
uint32_t cp_channel_ip6_begin(CP_CHANNEL_IP6*,uint32_t epoch,uint32_t slot,const uint32_t*lease,const CP_CHANNEL_CONFIG*);
/* Enable caller-authorized standard enrollment on this accepted connection.
 * Lease is checked before touching the underlying protocol. Same constraints
 * as cp_channel_enroll; no endpoint is enabled by a normal begin. */
uint32_t cp_channel_ip6_enroll(CP_CHANNEL_IP6*,const CP_SETUP_CONFIG*,uint32_t now);
/* Four bounded passes. OK/WAIT live; CLOSED orderly completion; other values
 * terminal. Raw TCP suffix remains owned across the plaintext/encrypted switch.
 * Sent/received count actual TCP wire bytes, not decrypted plaintext lengths. */
uint32_t cp_channel_ip6_step(CP_CHANNEL_IP6*,uint32_t now);
/* Optional nonblocking output gate, evaluated before every TCP write. A false
 * result queues no bytes and advances no protocol state. Normal deadlines,
 * generation checks and stop callbacks still apply. Gate must not reenter or
 * mutate the channel. Null retains the ordinary step behavior and ABI. */
typedef uint32_t (*CP_CHANNEL_SEND_GATE)(void*user);
uint32_t cp_channel_ip6_step_gated(CP_CHANNEL_IP6*,uint32_t now,CP_CHANNEL_SEND_GATE,void*user);
void cp_channel_ip6_stop(CP_CHANNEL_IP6*);
#endif
