#ifndef GM_PCM_OUT_H
#define GM_PCM_OUT_H
#include "speech-use.h"
#define GM_PCM_SLOTS 8u
#define GM_PCM_BYTES 16384u
#define GM_PCM_STALL_MS 5000u
#define GM_PCM_LIFETIME_MS 30000u
enum {GM_PCM_CLOSED,GM_PCM_OPENING,GM_PCM_READY,GM_PCM_UNKNOWN};
enum {GM_PCM_FREE,GM_PCM_PREPARED,GM_PCM_SUBMITTING,GM_PCM_QUEUED,GM_PCM_BUFFER_UNKNOWN};
typedef struct {GM_U8*data;GM_U32 length,recorded,user;volatile GM_U32 flags;GM_U32 loops,next,reserved;} GM_PCM_HEADER;
typedef struct {unsigned short format,channels;GM_U32 rate,bytes_per_second;unsigned short alignment,bits,extra;} GM_PCM_FORMAT;
typedef struct {
 GM_U32(*open)(GM_U32*,GM_U32,const GM_PCM_FORMAT*,void*,void*);
 GM_U32(*prepare)(GM_U32,GM_PCM_HEADER*);
 GM_U32(*write)(GM_U32,GM_PCM_HEADER*);
 GM_U32(*unprepare)(GM_U32,GM_PCM_HEADER*);
 GM_U32(*reset)(GM_U32);
 GM_U32(*close)(GM_U32);
} GM_PCM_API;
typedef struct {GM_PCM_HEADER header;volatile GM_U32 phase,done;GM_U32 submitted_at;GM_U8 bytes[GM_PCM_BYTES];} GM_PCM_BUFFER;
typedef struct {GM_U32 phase,wave,grant_epoch,error,cause_error,last_progress;GM_PCM_API api;GM_PCM_BUFFER buffers[GM_PCM_SLOTS];} GM_PCM_OUT;
void gm_pcm_init(GM_PCM_OUT*);
GM_U32 gm_pcm_open(GM_PCM_OUT*,const GM_PCM_API*,const GM_SPEECH_USE*);
GM_U32 gm_pcm_submit(GM_PCM_OUT*,const GM_SPEECH_USE*,const void*,GM_U32,GM_U32);
GM_U32 gm_pcm_poll(GM_PCM_OUT*,GM_U32);
GM_U32 gm_pcm_close(GM_PCM_OUT*);
/* Driver callback only records completion; worker owns resource mutation. */
void gm_pcm_callback(GM_U32,GM_U32,void*,GM_U32,GM_U32);
#endif
