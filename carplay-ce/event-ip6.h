/* SPDX-License-Identifier: GPL-3.0-or-later
 * Events key labels follow LIVI session_keys.rs by Lasse Heitgres. */
#ifndef CP_EVENT_IP6_H
#define CP_EVENT_IP6_H
#include "control-channel.h"
#include "ip6.h"
enum {CP_EVENT_OK,CP_EVENT_WAIT,CP_EVENT_INVALID,CP_EVENT_STALE,CP_EVENT_AUTH,CP_EVENT_TIMEOUT,CP_EVENT_LIMIT,CP_EVENT_CLOSED};
typedef struct {uint32_t listener,slot,control_slot,port;const uint32_t*lease;} CP_EVENT_IP6_CONFIG;
typedef struct {
 CP_CONTROL_CHANNEL*control;CP_EVENT_IP6_CONFIG config;CP_CONTROL_CIPHER cipher;
 uint32_t epoch,generation,active,opened,owned,committed,started,closing,deadline,error,rx_bytes,rx_offset,used;
 uint32_t received,sent,records,accepted;
 uint8_t fingerprint[64],peer[16],read_key[32],write_key[32],rx[4096];
} CP_EVENT_IP6;
/* Serialized control/network/consumer owner, initially zeroed. Prepare only
 * after full M4 commit; takes peer/keys from that verified control connection.
 * Retain this context (including fingerprint) across stop/rebegin: a shared
 * secret can reserve events only once, even if listen fails. Fresh pairing
 * resets the ledger. Commit follows the full encrypted initial SETUP reply.
 * Before commit, step does not accept/read/write. Reservation expires in 10s.
 * One accepted peer only; listener is removed before the cipher starts, so
 * neither EOF nor failure can restart event nonces with the same shared key.
 * Config copied, lease stable/disjoint through cleanup; increment before reuse.
 * Stop erases secrets/plaintext immediately. If unlisten fails, keep stepping
 * the retained context until opened/closing clear. Stale cleanup touches no IO.
 * Plain views borrow cipher storage through consume/stop/failure; consumer
 * must quiesce before control teardown. No RTSP/event semantics or HID dispatch
 * is implied by raw authenticated plaintext delivery. No default advertisement. */
uint32_t cp_event_ip6_prepare(CP_EVENT_IP6*,CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_EVENT_IP6_CONFIG*,uint32_t now);
uint32_t cp_event_ip6_commit(CP_EVENT_IP6*,uint32_t epoch,uint32_t now);
uint32_t cp_event_ip6_step(CP_EVENT_IP6*,uint32_t now);
uint32_t cp_event_ip6_plain(CP_EVENT_IP6*,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_event_ip6_consume(CP_EVENT_IP6*,uint32_t token,uint32_t now);
uint32_t cp_event_ip6_send(CP_EVENT_IP6*,const uint8_t*,uint32_t bytes,uint32_t now);
void cp_event_ip6_stop(CP_EVENT_IP6*);
#endif
