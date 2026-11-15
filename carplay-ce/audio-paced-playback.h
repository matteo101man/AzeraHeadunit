/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_PACED_PLAYBACK_H
#define CP_AUDIO_PACED_PLAYBACK_H
#include "audio-playback.h"
#include "audio-jitter.h"
typedef struct {CP_AUDIO_PLAYBACK playback;CP_AUDIO_JITTER jitter;uint32_t active,epoch,pending,pending_at,dropped,submitted;uint8_t pcm[CP_JITTER_BYTES];} CP_AUDIO_PACED;
/* Optional PCM playout worker. The same independent local output lease as
 * audio-playback is mandatory. Push authenticated/endian-converted PCM only.
 * Warmup must finish before accepting samples. Step once per worker iteration.
 * No route acquisition or format negotiation occurs here. */
uint32_t cp_audio_paced_begin(CP_AUDIO_PACED*,const CP_AUDIO_WAVE_API*,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels,uint32_t frames,uint32_t latency_ms,uint32_t now);
uint32_t cp_audio_paced_push(CP_AUDIO_PACED*,uint32_t epoch,uint32_t sample,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_audio_paced_step(CP_AUDIO_PACED*,uint32_t now);
uint32_t cp_audio_paced_close(CP_AUDIO_PACED*);
/* Video timestamp must first be mapped to this audio sample clock by the
 * negotiated timing/RTCP layer. Returns a signed delay relative to local now.
 * This does not infer a relationship between unrelated phone clocks. */
uint32_t cp_audio_paced_video_delay(CP_AUDIO_PACED*,uint32_t epoch,uint32_t sample,uint32_t now,int32_t*delay_ms);
#endif
