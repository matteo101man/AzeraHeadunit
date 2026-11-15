/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_PLAYBACK_H
#define CP_AUDIO_PLAYBACK_H
#include "audio-stream.h"
#define CP_AUDIO_PLAY_SLOTS 4u
typedef struct {uint8_t*data;uint32_t bytes,recorded,user;volatile uint32_t flags;uint32_t loops,next,reserved;} CP_AUDIO_WAVE_HEADER;
typedef struct {uint16_t format,channels;uint32_t rate,bytes_per_second;uint16_t alignment,bits,extra;} CP_AUDIO_WAVE_FORMAT;
typedef struct {
 uint32_t (*open)(uint32_t*,uint32_t,const CP_AUDIO_WAVE_FORMAT*,void*,void*);
 uint32_t (*prepare)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*write)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*unprepare)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*reset)(uint32_t);
 uint32_t (*close)(uint32_t);
} CP_AUDIO_WAVE_API;
typedef struct {CP_AUDIO_WAVE_HEADER header;volatile uint32_t phase,done;uint32_t at;uint8_t data[CP_AUDIO_MAX];} CP_AUDIO_PLAY_BUFFER;
typedef struct {
 CP_AUDIO_WAVE_API api;const uint32_t*lease;
 uint32_t generation,epoch,active,closing,wave,rate,channels,error,driver_error,warming,warm_at;
 CP_AUDIO_PLAY_BUFFER buffers[CP_AUDIO_PLAY_SLOTS];
} CP_AUDIO_PLAYBACK;
/* One worker and a real callback driver; caller keeps owner/lease storage alive
 * until close succeeds. Lease is a separately arbitrated audio-output grant,
 * never pairing, RECORD or screen ownership. Generation revocation immediately
 * stops new submissions; worker must keep polling/closing to retire the driver.
 * Only copied S16LE, mono/stereo, supported exact rates; no automatic resample.
 * Four silent 10ms buffers warm the device first, with a 1500ms startup budget.
 * Poll returns WAIT until those buffers complete; do not start phone audio
 * until it returns OK. Real samples are never stored during warm-up.
 * At most four 50ms packets, 500ms callback watchdog. Failed driver calls retain
 * handle/header ownership until reset, unprepare and close actually succeed.
 * This module neither acquires the factory source nor advertises phone audio. */
uint32_t cp_audio_play_begin(CP_AUDIO_PLAYBACK*,const CP_AUDIO_WAVE_API*,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels,uint32_t now);
uint32_t cp_audio_play_submit(CP_AUDIO_PLAYBACK*,uint32_t epoch,const uint8_t*pcm,uint32_t bytes,uint32_t now);
uint32_t cp_audio_play_poll(CP_AUDIO_PLAYBACK*,uint32_t now);
uint32_t cp_audio_play_close(CP_AUDIO_PLAYBACK*);
void cp_audio_play_callback(uint32_t wave,uint32_t message,void*owner,uint32_t header,uint32_t unused);
extern const CP_AUDIO_WAVE_API cp_audio_ce_wave_api;
#endif
