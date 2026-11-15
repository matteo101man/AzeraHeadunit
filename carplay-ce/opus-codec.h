/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_OPUS_CODEC_H
#define CP_OPUS_CODEC_H
#include <stdint.h>
#define CP_OPUS_STATE_MAX 524288u
#define CP_OPUS_PACKET_MAX 1275u
typedef struct {void*state;uint32_t bytes,epoch,rate,channels,frames,encode,active,error;} CP_OPUS;
/* Caller-owned aligned state and disjoint PCM/packet storage. Portable fixed
 * point, no allocator, no floating point, 10/20 ms mono/stereo packets only.
 * This does not advertise an Apple format or acquire a factory audio route. */
uint32_t cp_opus_begin(CP_OPUS*,void*state,uint32_t capacity,uint32_t epoch,uint32_t rate,uint32_t channels,uint32_t frames,uint32_t encode);
uint32_t cp_opus_encode(CP_OPUS*,uint32_t epoch,const int16_t*pcm,uint32_t samples,uint8_t*out,uint32_t capacity,uint32_t*bytes);
uint32_t cp_opus_decode(CP_OPUS*,uint32_t epoch,const uint8_t*packet,uint32_t bytes,int16_t*pcm,uint32_t capacity,uint32_t*samples,uint32_t conceal_loss);
void cp_opus_stop(CP_OPUS*);
#endif
