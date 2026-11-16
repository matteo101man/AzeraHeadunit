#ifndef AZERA_MUSIC_WIRE_H
#define AZERA_MUSIC_WIRE_H
#include <stdint.h>
enum { GM_MUSIC_HEADER=36,GM_MUSIC_TEXT_MAX=2048,GM_MUSIC_START=1,GM_MUSIC_PCM=2,GM_MUSIC_STOP=3,GM_MUSIC_STATUS=4,GM_MUSIC_TEXT=5 };
typedef struct {uint32_t epoch,sequence,reply_sequence,start_ms,samples,ready,ended,failed,text_ms,complete,text_units;uint16_t text[2049];} GM_MUSIC_CLIENT;
/* A serialized owner supplies a NEW nonzero source epoch for every track,
 * seek, pause/resume or source change. Only contiguous 16k mono S16LE digital
 * playback PCM is accepted. Stored LRC takes priority outside this module.
 * This module never captures audio, acquires an audio route or uses a mic. */
uint32_t gm_music_begin(GM_MUSIC_CLIENT*,uint32_t epoch,uint32_t position_ms,uint8_t out[36]);
uint32_t gm_music_pcm(GM_MUSIC_CLIENT*,uint32_t epoch,uint32_t position_ms,const uint8_t*pcm,uint32_t frames,uint8_t*out,uint32_t capacity);
uint32_t gm_music_end(GM_MUSIC_CLIENT*,uint32_t epoch,uint8_t out[36]);
int gm_music_reply(GM_MUSIC_CLIENT*,const uint8_t*,uint32_t bytes);
void gm_music_clear(GM_MUSIC_CLIENT*);
#endif
