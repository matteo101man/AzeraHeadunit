/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_JITTER_H
#define CP_AUDIO_JITTER_H
#include <stdint.h>
#define CP_JITTER_SLOTS 8u
#define CP_JITTER_BYTES 8192u
typedef struct {uint32_t valid,sample;uint8_t pcm[CP_JITTER_BYTES];} CP_JITTER_SLOT;
typedef struct {uint32_t active,epoch,rate,channels,frames,bytes,target_ms,anchor,at,next,started,queued,late,duplicates,underruns;CP_JITTER_SLOT slots[CP_JITTER_SLOTS];} CP_AUDIO_JITTER;
/* Exact-duration PCM packets indexed by authenticated RTP sample time. No
 * unbounded queue or wall-clock dependency. Network producer and playout
 * consumer must be serialized. Output is a copy; no borrowed ring pointers.
 * Missing due packets become silence; late/replayed packets never rewind.
 * Target delay is 20..120 ms; an eight-packet reorder window bounds memory.
 * Revocation/stop erases every queued sample. */
uint32_t cp_jitter_begin(CP_AUDIO_JITTER*,uint32_t epoch,uint32_t rate,uint32_t channels,uint32_t frames,uint32_t target_ms);
uint32_t cp_jitter_push(CP_AUDIO_JITTER*,uint32_t epoch,uint32_t sample,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_jitter_pop(CP_AUDIO_JITTER*,uint32_t epoch,uint8_t*out,uint32_t capacity,uint32_t*bytes,uint32_t*sample,uint32_t now);
void cp_jitter_stop(CP_AUDIO_JITTER*);
#endif
