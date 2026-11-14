/* Private worker backend. Caller holds exclusive ownership and a valid grant. */
#include "pcm-out.c"
extern GM_U32 waveOutOpen(GM_U32*,GM_U32,const GM_PCM_FORMAT*,GM_U32,GM_U32,GM_U32);
extern GM_U32 waveOutPrepareHeader(GM_U32,GM_PCM_HEADER*,GM_U32);
extern GM_U32 waveOutWrite(GM_U32,GM_PCM_HEADER*,GM_U32);
extern GM_U32 waveOutUnprepareHeader(GM_U32,GM_PCM_HEADER*,GM_U32);
extern GM_U32 waveOutReset(GM_U32);
extern GM_U32 waveOutClose(GM_U32);
static GM_U32 gm_pcm_ce_open(GM_U32*h,GM_U32 device,const GM_PCM_FORMAT*f,void*callback,void*context){return waveOutOpen(h,device,f,(GM_U32)callback,(GM_U32)context,0x30000);}
static GM_U32 gm_pcm_ce_prepare(GM_U32 h,GM_PCM_HEADER*p){return waveOutPrepareHeader(h,p,sizeof *p);}
static GM_U32 gm_pcm_ce_write(GM_U32 h,GM_PCM_HEADER*p){return waveOutWrite(h,p,sizeof *p);}
static GM_U32 gm_pcm_ce_unprepare(GM_U32 h,GM_PCM_HEADER*p){return waveOutUnprepareHeader(h,p,sizeof *p);}
static const GM_PCM_API gm_pcm_ce_api={gm_pcm_ce_open,gm_pcm_ce_prepare,gm_pcm_ce_write,gm_pcm_ce_unprepare,waveOutReset,waveOutClose};
