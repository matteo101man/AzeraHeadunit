/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_IP6_H
#define CP_AUDIO_IP6_H
#include "audio-stream.h"
#include "ip6.h"
#define CP_AUDIO_UDP_MAX 1452u
#define CP_AUDIO_UDP_PCM (CP_AUDIO_UDP_MAX-CP_AUDIO_HEADER-CP_AUDIO_TAIL)
typedef struct {
 uint32_t data_slot,control_slot,data_port,control_port,phone_port,peer_data_port;
 uint32_t payload_type,rate,channels,frames;
 const uint32_t*lease;const uint32_t*input_lease;uint8_t peer[16];
} CP_AUDIO_IP6_CONFIG;
typedef struct {
 CP_AUDIO_STREAM stream;CP_AUDIO_IP6_CONFIG config;
 uint32_t epoch,generation,input_generation,active,owned,closing,committed,recorded,deadline,error;
 uint32_t received,dropped,controls,sent,expired,queued,queued_at,queued_bytes;
 uint8_t rx[CP_AUDIO_UDP_MAX],tx[CP_AUDIO_UDP_MAX];
} CP_AUDIO_IP6;
/* Initially zeroed, one serialized network/control/consumer owner. Config and
 * key inputs are copied; caller plaintext/lease storage lives through stop.
 * The session reserves IDs in its shared screen/audio ledger BEFORE begin.
 * Peer comes from authenticated control; peer_data_port=0 accepts any nonzero
 * source port from that IPv6 address. phone_port is a separate mic destination.
 * Reserve distinct data/control UDP slots/ports; account for timing/discovery.
 * No device, codec, playout clock, RTSP router or feature advertisement here.
 * PCM16 only; exact frames when specified, <=50ms and <=1416 payload bytes.
 * Begin reserves IO; commit follows the full encrypted SETUP reply; record
 * follows authenticated RECORD (or an already-recorded session). Neither is a
 * factory audio grant. Record flushes pre-RECORD datagrams without decrypting.
 * Control datagrams are drained, never treated as grants/PCM. RTCP recovery
 * and jitter scheduling are not implemented. Call step frequently.
 * Views are S16BE and expire 250ms after processing; consume before reuse.
 * Mic send requires a distinct explicit input lease; revoke before source
 * switch/disconnect. The higher capture owner enforces microphone permission.
 * WAIT retains the exact sealed packet/nonce for bounded retry; expiry burns
 * the nonce and wipes the packet. A revoked input lease does not close output.
 * Stop wipes keys/PCM immediately; retry while WAIT to retire owned sockets.
 * Increment the network lease before slot reuse; stale cleanup never closes
 * a replacement generation's sockets. Token counters survive restart. */
uint32_t cp_audio_ip6_begin(CP_AUDIO_IP6*,uint32_t epoch,const CP_AUDIO_IP6_CONFIG*,const uint8_t keys[64],uint8_t*plain,uint32_t capacity,uint32_t now);
uint32_t cp_audio_ip6_commit(CP_AUDIO_IP6*,uint32_t epoch,uint32_t now);
uint32_t cp_audio_ip6_record(CP_AUDIO_IP6*,uint32_t epoch,uint32_t now);
uint32_t cp_audio_ip6_step(CP_AUDIO_IP6*,uint32_t now);
uint32_t cp_audio_ip6_output(CP_AUDIO_IP6*,uint32_t epoch,const uint8_t**,uint32_t*,uint32_t*,uint32_t now);
uint32_t cp_audio_ip6_consume(CP_AUDIO_IP6*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_audio_ip6_send(CP_AUDIO_IP6*,uint32_t epoch,const uint8_t*pcm_be,uint32_t bytes,uint32_t samples,uint32_t now);
uint32_t cp_audio_ip6_stop(CP_AUDIO_IP6*);
#endif
