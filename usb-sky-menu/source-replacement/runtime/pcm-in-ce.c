/* Private worker backend; external microphone arbitration is required. */
#include "pcm-in.c"
extern GM_U32 waveInOpen(GM_U32*,GM_U32,const GM_PCM_FORMAT*,GM_U32,GM_U32,GM_U32);
extern GM_U32 waveInPrepareHeader(GM_U32,GM_PCM_HEADER*,GM_U32);
extern GM_U32 waveInAddBuffer(GM_U32,GM_PCM_HEADER*,GM_U32);
extern GM_U32 waveInStart(GM_U32);
extern GM_U32 waveInReset(GM_U32);
extern GM_U32 waveInUnprepareHeader(GM_U32,GM_PCM_HEADER*,GM_U32);
extern GM_U32 waveInClose(GM_U32);
_Static_assert(sizeof(GM_PCM_HEADER)==32,"ARM wave header ABI");
_Static_assert(sizeof(GM_PCM_FORMAT)==20,"ARM wave format ABI");
static GM_U32 gm_input_ce_open(GM_U32*h,GM_U32 d,const GM_PCM_FORMAT*f,void*cb,void*ctx){return waveInOpen(h,d,f,(GM_U32)cb,(GM_U32)ctx,0x30000);}
static GM_U32 gm_input_ce_prepare(GM_U32 h,GM_PCM_HEADER*p){return waveInPrepareHeader(h,p,sizeof *p);}
static GM_U32 gm_input_ce_add(GM_U32 h,GM_PCM_HEADER*p){return waveInAddBuffer(h,p,sizeof *p);}
static GM_U32 gm_input_ce_unprepare(GM_U32 h,GM_PCM_HEADER*p){return waveInUnprepareHeader(h,p,sizeof *p);}
static const GM_INPUT_API gm_input_ce_api={gm_input_ce_open,gm_input_ce_prepare,gm_input_ce_add,waveInStart,waveInReset,gm_input_ce_unprepare,waveInClose};
