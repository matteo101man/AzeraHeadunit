/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-playback.h"
extern uint32_t waveOutOpen(uint32_t*,uint32_t,const CP_AUDIO_WAVE_FORMAT*,uint32_t,uint32_t,uint32_t);
extern uint32_t waveOutPrepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutWrite(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutUnprepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutReset(uint32_t);
extern uint32_t waveOutClose(uint32_t);
static uint32_t play_ce_open(uint32_t*h,uint32_t d,const CP_AUDIO_WAVE_FORMAT*f,void*cb,void*c){return waveOutOpen(h,d,f,(uint32_t)cb,(uint32_t)c,0x30000);}
static uint32_t play_ce_prepare(uint32_t h,CP_AUDIO_WAVE_HEADER*p){return waveOutPrepareHeader(h,p,sizeof(*p));}
static uint32_t play_ce_write(uint32_t h,CP_AUDIO_WAVE_HEADER*p){return waveOutWrite(h,p,sizeof(*p));}
static uint32_t play_ce_unprepare(uint32_t h,CP_AUDIO_WAVE_HEADER*p){return waveOutUnprepareHeader(h,p,sizeof(*p));}
const CP_AUDIO_WAVE_API cp_audio_ce_wave_api={play_ce_open,play_ce_prepare,play_ce_write,play_ce_unprepare,waveOutReset,waveOutClose};
