/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_RECEIVER_H
#define CP_AUDIO_RECEIVER_H
#include "audio-session.h"
#include "audio-playback.h"
#include "control-channel-ip6.h"
#include "audio-jitter.h"
typedef struct {const CP_AUDIO_WAVE_API*wave;const uint32_t*output_lease;uint32_t device;CP_AUDIO_JITTER*jitter;uint32_t latency_ms;} CP_AUDIO_RECEIVER_CONFIG;
typedef struct {
 CP_AUDIO_SESSION*session;CP_CONTROL_CHANNEL*control;const CP_CHANNEL_MEDIA*base;
 CP_AUDIO_RECEIVER_CONFIG config;CP_AUDIO_PLAYBACK playback;
 uint32_t epoch,bound,closing,pending_token,error,submitted,expired,paced_bytes,paced_at;
 uint8_t pcm[CP_AUDIO_UDP_PCM];
} CP_AUDIO_RECEIVER;
/* Serialized nonblocking playback/session coordinator. Bind before input;
 * use cp_channel_ip6_step_gated(...,cp_audio_receiver_output_ready,c) for ALL
 * control pumping, and step this owner before that transport step. The gate
 * holds the entire audio SETUP reply until the real driver finishes its four
 * silent warmup buffers. No sleep, wait loop or 200-before-warmup fallback.
 * The independent output lease comes from the resource/factory owner, never
 * pairing, RECORD or a successful protocol reply. No grant means no wave open.
 * Config and all owners/leases/buffers remain disjoint/alive until cleanup.
 * PCM is copied/endian-converted only while fresh; driver buffers own copies.
 * Audio-only teardown/revocation retires playback and keeps the screen session.
 * Driver failures/cleanup retain native handles until reset/unprepare/close
 * succeed. Pending reply failures are terminal: caller stops control/transport.
 * Optional caller-owned jitter ring schedules exact negotiated PCM packets;
 * set jitter=NULL for the existing immediate path. The ring must be disjoint
 * from all owners and plaintext buffers and retained through stop. No factory
 * acquisition, microphone capture, RTCP clock recovery or /info policy. */
uint32_t cp_audio_receiver_bind(CP_AUDIO_RECEIVER*,CP_AUDIO_SESSION*,CP_SESSION_SETUP*,CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_SESSION_SETUP_CONFIG*,const CP_AUDIO_SESSION_CONFIG*,const CP_AUDIO_RECEIVER_CONFIG*);
uint32_t cp_audio_receiver_output_ready(void*);
uint32_t cp_audio_receiver_step(CP_AUDIO_RECEIVER*,uint32_t now);
void cp_audio_receiver_stop(CP_AUDIO_RECEIVER*);
#endif
