/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_OFFER_H
#define CP_AUDIO_OFFER_H
#include "screen-offer.h"
#include "audio-stream.h"
enum {CP_AUDIO_PROFILE_MEDIA=1,CP_AUDIO_PROFILE_CALL,CP_AUDIO_PROFILE_SPEECH,CP_AUDIO_PROFILE_ALERT};
typedef struct {
 uint32_t type,format,rate,channels,frames,latency_ms,phone_port,profile;
 uint32_t id_bytes,id_integer,label_bytes;uint64_t id_number;
 uint8_t id[96],label[64];
} CP_AUDIO_OFFER;
/* One audio stream per call, types 100/101/102. Exact supported S16BE PCM
 * formats only; no codec fallback, bitmask guessing or implicit stream ID.
 * framesPerPacket, when supplied, must fit the existing 50ms/8192-byte owner.
 * Missing frames is zero (not a fabricated packet duration). Unknown printable
 * audioType labels retain alert routing; missing audioType defaults to media.
 * Parsing retires all borrowed plist data on every return.
 * AAC/Opus negotiation is deferred until their codecs are implemented. */
uint32_t cp_audio_offer(CP_BP_VIEW*,const uint8_t*,uint32_t,CP_AUDIO_OFFER*);
/* MUST use the same CP_SCREEN_IDS_OWNER as the session's screen setup: screen
 * and audio share DataStream output HKDF labels. Reserve before any socket or
 * device allocation; failures after reservation burn the ID. Never clear this
 * ledger on stream teardown. Begin/stop use cp_screen_ids_begin/stop.
 * Caller buffers/owner/parser/input are disjoint, serialized and kept alive.
 * Successful setup is not RECORD, an audio-output grant or microphone consent.
 * No RTSP dispatch, sockets, playback, advertisement or microphone capture. */
uint32_t cp_audio_ids_prepare(CP_SCREEN_IDS_OWNER*,CP_BP_VIEW*,const uint8_t*,uint32_t,CP_AUDIO_OFFER*,uint8_t keys[64]);
#endif
