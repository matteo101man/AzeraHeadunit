/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_MICROPHONE_UPLINK_H
#define CP_MICROPHONE_UPLINK_H
#include "audio-ip6.h"
#include "../usb-sky-menu/source-replacement/runtime/microphone.h"
typedef struct {CP_AUDIO_IP6*audio;GM_MICROPHONE dsp;uint32_t active,session_epoch,input_generation,source,capture_epoch,accepted,failed;uint8_t pcm[CP_AUDIO_UDP_PCM],wire[CP_AUDIO_UDP_PCM];} CP_MIC_UPLINK;
/* One serialized capture/network worker. The source backend must already have
 * user consent and be acquired; previous capture callbacks must be joined.
 * Input lease comes from local mic policy, never RECORD or screen ownership.
 * Only exact negotiated mono PCM16 packets, no implicit resampling. Captured_at
 * is local monotonic time from the capture callback or authenticated ingress.
 * An accepted packet returning WAIT is owned by audio-ip6; do not submit again.
 * Its normal step retries the same ciphertext/nonce, not fresh encryption. */
uint32_t cp_mic_uplink_begin(CP_MIC_UPLINK*,CP_AUDIO_IP6*,uint32_t source,uint32_t capture_epoch,uint32_t gain_q8);
uint32_t cp_mic_uplink_submit(CP_MIC_UPLINK*,uint32_t source,uint32_t capture_epoch,uint32_t sequence,const uint8_t*pcm_le,uint32_t samples,uint32_t captured_at,uint32_t now);
uint32_t cp_mic_uplink_current(CP_MIC_UPLINK*);
void cp_mic_uplink_stop(CP_MIC_UPLINK*);
#endif
