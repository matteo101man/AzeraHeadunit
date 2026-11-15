/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_SESSION_H
#define CP_AUDIO_SESSION_H
#include "session-setup.h"
#include "audio-offer.h"
#include "audio-ip6.h"
typedef struct {
 uint32_t data_slot,control_slot,data_port,control_port;
 const uint32_t*input_lease;uint8_t*plain;uint32_t capacity;
} CP_AUDIO_SESSION_CONFIG;
typedef struct {
 CP_SESSION_SETUP*session;CP_CONTROL_CHANNEL*control;const CP_CHANNEL_MEDIA*base;
 CP_AUDIO_SESSION_CONFIG config;CP_AUDIO_IP6 audio;CP_AUDIO_OFFER offer;
 uint32_t epoch,generation,bound,closing,prepared,kind,child_token,next_token,token,error;
} CP_AUDIO_SESSION;
/* Optional composite session router, installed before any control input by
 * binding the existing initial/screen session then wrapping its static ops.
 * Does not change the screen/session/control IPC layouts or /info policy.
 * Caller retains all owners, leases and disjoint payload buffers until final
 * cleanup. One serialized network/control/consumer; no asynchronous borrowed
 * PCM across stop. Reserve discovery/timing separately from these UDP slots.
 * Single-stream SETUPs, screen or audio; concurrent screen + one PCM stream.
 * Shared screen/audio stream-ID ledger prevents cross-protocol key reuse.
 * SETUP reply enters encrypted transport completely before UDP commit. Audio
 * waits for authenticated RECORD; an already-recorded session starts newly
 * committed audio immediately. RECORD and pairing never grant factory audio.
 * Audio-only teardown preserves screen/timing/events and the nonce ledger.
 * Full teardown/stop wipes keys immediately and retains retryable IO cleanup.
 * Audio grants/device warmup, codecs, jitter/RTCP and capability advertisement
 * remain higher owner responsibilities; this does not acquire a microphone.
 * Audio input lease must be independently authorized and separate from the
 * network lease. Output uses c->audio API after stepping this router. */
uint32_t cp_audio_session_bind(CP_AUDIO_SESSION*,CP_SESSION_SETUP*,CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_SESSION_SETUP_CONFIG*,const CP_AUDIO_SESSION_CONFIG*);
uint32_t cp_audio_session_step(CP_AUDIO_SESSION*,uint32_t now);
void cp_audio_session_stop(CP_AUDIO_SESSION*);
#endif
