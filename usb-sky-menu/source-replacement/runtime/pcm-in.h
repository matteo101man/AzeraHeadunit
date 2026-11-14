#ifndef GM_PCM_IN_H
#define GM_PCM_IN_H
#include "pcm-out.h"
/* Local bounds, not claims about the factory's 50-buffer allocation. */
#define GM_INPUT_SLOTS 8u
#define GM_INPUT_BYTES 2200u
#define GM_INPUT_STALL_MS 5000u
enum {GM_INPUT_CLOSED,GM_INPUT_OPENING,GM_INPUT_STOPPED,GM_INPUT_STARTING,GM_INPUT_RUNNING,GM_INPUT_UNKNOWN};
enum {GM_INPUT_FREE,GM_INPUT_PREPARED,GM_INPUT_SUBMITTING,GM_INPUT_QUEUED,GM_INPUT_BORROWED,GM_INPUT_BUFFER_UNKNOWN};
typedef struct {
 GM_U32(*open)(GM_U32*,GM_U32,const GM_PCM_FORMAT*,void*,void*);
 GM_U32(*prepare)(GM_U32,GM_PCM_HEADER*);
 GM_U32(*add)(GM_U32,GM_PCM_HEADER*);
 GM_U32(*start)(GM_U32);
 GM_U32(*reset)(GM_U32);
 GM_U32(*unprepare)(GM_U32,GM_PCM_HEADER*);
 GM_U32(*close)(GM_U32);
} GM_INPUT_API;
typedef struct {GM_PCM_HEADER header;volatile GM_U32 phase,done;GM_U8 bytes[GM_INPUT_BYTES];} GM_INPUT_BUFFER;
typedef struct {
 GM_U32 phase,wave,rate,epoch,authorized,error,cause_error,borrowed,cursor,last_progress;
 GM_INPUT_API api;GM_INPUT_BUFFER buffers[GM_INPUT_SLOTS];
} GM_PCM_IN;
/* All resource mutations run on one owner worker. The state must outlive
 * callbacks and borrowed PCM; never reinitialize an owner with live resources. */
void gm_input_init(GM_PCM_IN*);
GM_U32 gm_input_open(GM_PCM_IN*,const GM_INPUT_API*,GM_U32,GM_U32,GM_U32);
GM_U32 gm_input_start(GM_PCM_IN*,GM_U32,GM_U32);
GM_U32 gm_input_poll(GM_PCM_IN*,GM_U32);
GM_U32 gm_input_has(GM_PCM_IN*);
GM_U32 gm_input_get(GM_PCM_IN*,const void**,GM_U32*,GM_U32);
GM_U32 gm_input_return(GM_PCM_IN*,const void*);
void gm_input_revoke(GM_PCM_IN*);
GM_U32 gm_input_stop(GM_PCM_IN*);
GM_U32 gm_input_close(GM_PCM_IN*);
void gm_input_callback(GM_U32,GM_U32,void*,GM_U32,GM_U32);
#endif
