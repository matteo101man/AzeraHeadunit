/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI audio stream/uplink by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_AUDIO_STREAM_H
#define CP_AUDIO_STREAM_H
#include "crypto.h"
#define CP_AUDIO_HEADER 12u
#define CP_AUDIO_TAIL 24u
#define CP_AUDIO_MAX 8192u
#define CP_AUDIO_FRESH_MS 250u
enum {CP_AUDIO_OK,CP_AUDIO_WAIT,CP_AUDIO_INVALID,CP_AUDIO_STALE,CP_AUDIO_AUTH,CP_AUDIO_TIMEOUT,CP_AUDIO_LIMIT,CP_AUDIO_CLOSED,CP_AUDIO_REPLAY};
typedef struct {
 uint32_t epoch,active,next_token,token,ready,bytes,sample,ssrc,sequence,payload_type,capacity,at,seen;
 uint64_t high,window,nonce;
 uint32_t tx_sequence,tx_sample;
 uint8_t read_key[32],write_key[32];uint8_t*plain;
} CP_AUDIO_STREAM;
/* Serialized UDP owner, initially zeroed. Distinct output/input stream keys;
 * use fresh stream IDs per paired session. Stop cannot authorize key reuse.
 * Exact 12-byte RTP headers only; no clear-payload compatibility fallback.
 * AAD authenticates timestamp and SSRC, not the first four header bytes.
 * Payload type is validated structurally; RTP sequence is only advisory.
 * The authenticated nonce has a 64-packet replay/reordering window.
 * One caller-owned plaintext buffer; consume before receiving another packet.
 * Unconsumed output expires after 250ms without resetting keys or replay state.
 * No socket, codec, jitter/playout scheduling, RTSP or device ownership here. */
uint32_t cp_audio_keys(uint8_t out[64],const uint8_t shared[32],const uint8_t*id,uint32_t bytes);
uint32_t cp_audio_begin(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t keys[64],uint32_t payload_type,uint8_t*plain,uint32_t capacity);
uint32_t cp_audio_receive(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t*packet,uint32_t bytes,uint32_t now);
uint32_t cp_audio_output(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_audio_consume(CP_AUDIO_STREAM*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_audio_tick(CP_AUDIO_STREAM*,uint32_t now);
/* Caller supplies wire-format encoded payload and samples per channel. A
 * successful seal consumes a nonce even if UDP later drops the packet. Retain
 * that packet across transport WAIT; never seal it again as a retry. RTP's
 * 16/32-bit counters wrap normally; the 64-bit crypto nonce never wraps.
 * Out parameters and packet/payload must be disjoint from the owner/buffer. */
uint32_t cp_audio_seal(CP_AUDIO_STREAM*,uint32_t epoch,uint8_t*packet,uint32_t capacity,uint32_t*bytes,const uint8_t*payload,uint32_t payload_bytes,uint32_t samples);
/* S16LE <-> S16BE; exact in-place conversion or disjoint buffers. Stereo stays
 * interleaved. Odd byte counts and partial overlap are rejected unchanged. */
uint32_t cp_audio_pcm16(uint8_t*out,const uint8_t*in,uint32_t bytes);
void cp_audio_stop(CP_AUDIO_STREAM*);
#endif
