/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_NATIVE_MICROPHONE_H
#define CP_NATIVE_MICROPHONE_H
#include "microphone-uplink.h"
#include "../usb-sky-menu/source-replacement/runtime/pcm-in.h"
typedef struct {GM_PCM_IN capture;GM_INPUT_API backend;CP_MIC_UPLINK*uplink;uint32_t(*clock)(void);volatile uint32_t captured[GM_INPUT_SLOTS],stamped[GM_INPUT_SLOTS];uint32_t active,closing,epoch,sequence,used,first_at,packets,dropped;uint8_t staging[CP_AUDIO_UDP_PCM];} CP_NATIVE_MIC;
/* Serialized worker and native callback. Local factory/Voice_Handler exclusion
 * and explicit input consent must already be held by the caller, through close.
 * Feed the existing CE waveIn API via backend. Only the negotiated 16 kHz mono
 * path is supported; native 1100-sample buffers are repacketized without loss of
 * source timestamps into exact uplink packet sizes. No automatic resampling.
 * clock must be the local capture clock (GetTickCount), safe in the callback.
 * A failed close retains the capture owner; keep stepping/closing until success.
 */
uint32_t cp_native_mic_begin(CP_NATIVE_MIC*,CP_MIC_UPLINK*,const GM_INPUT_API*,uint32_t(*clock)(void));
uint32_t cp_native_mic_step(CP_NATIVE_MIC*,uint32_t now);
uint32_t cp_native_mic_close(CP_NATIVE_MIC*);
#endif
