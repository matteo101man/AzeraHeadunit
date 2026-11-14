#ifndef AZERA_MICROPHONE_STREAM_H
#define AZERA_MICROPHONE_STREAM_H
#include <stdint.h>
/* Transport-independent PCM contract. Requires an authenticated, confidential
 * transport and explicit phone/headunit consent before am_begin. No sockets,
 * pairing, microphone acquisition or clock synchronization are provided here.
 * CE issues a credit; phone must capture AFTER receiving it. Its echo bounds
 * end-to-end freshness using CE's own clock, including network queue latency. */
#define AM_RATE 16000u
#define AM_SAMPLES 320u
#define AM_REQUEST_BYTES 16u
#define AM_FRAME_BYTES 672u
#define AM_CREDITS 4u
#define AM_FRESH_MS 250u
typedef struct{uint32_t id,at;} AMCredit;
typedef struct{uint32_t source,epoch,issued,received,active;AMCredit credit[AM_CREDITS];} AMReceiver;
static uint32_t am_u32(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void am_put(uint8_t*p,uint32_t n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);p[2]=(uint8_t)(n>>16);p[3]=(uint8_t)(n>>24);}
static void am_init(AMReceiver*s){unsigned i;if(s)for(i=0;i<sizeof *s;i++)((uint8_t*)s)[i]=0;}
static int am_begin(AMReceiver*s,uint32_t source,uint32_t epoch){
 if(!s||s->active||source<2||source>3||!epoch||epoch<=s->epoch)return 0;
 s->source=source;s->epoch=epoch;s->issued=s->received=0;s->active=1;return 1;
}
static void am_end(AMReceiver*s){unsigned i;if(!s)return;s->active=s->source=0;for(i=0;i<AM_CREDITS;i++)s->credit[i].id=0;}
static int am_request(AMReceiver*s,uint32_t now,uint8_t*out){unsigned i;
 if(!s||!out||!s->active||s->issued==0xffffffffu)return 0;
 for(i=0;i<AM_CREDITS;i++)if(!s->credit[i].id||now-s->credit[i].at>AM_FRESH_MS){
  uint32_t id=++s->issued;s->credit[i].id=id;s->credit[i].at=now;
  out[0]='A';out[1]='Z';out[2]='Q';out[3]='1';am_put(out+4,s->epoch);am_put(out+8,id);am_put(out+12,s->source);return 1;
 }return 0;
}
/* Exact complete frames only. A stream adapter must assemble the fixed length
 * with bounded reads/deadlines and close on malformed input, not resynchronize.
 * Refusal leaves receiver, output PCM and capture tick unchanged. */
static int am_receive(AMReceiver*s,const uint8_t*frame,unsigned n,uint32_t now,uint8_t*pcm,uint32_t*captured_at){unsigned i,k;uint32_t sequence,ticket;
 if(!s||!frame||!pcm||!captured_at||!s->active||n!=AM_FRAME_BYTES)return 0;
 if(frame[0]!='A'||frame[1]!='Z'||frame[2]!='M'||frame[3]!='1'||am_u32(frame+4)!=s->source||am_u32(frame+8)!=s->epoch)return 0;
 sequence=am_u32(frame+12);ticket=am_u32(frame+16);
 if(!sequence||sequence<=s->received||!ticket||am_u32(frame+20)!=AM_SAMPLES||am_u32(frame+24)!=AM_RATE||am_u32(frame+28)!=AM_SAMPLES*2)return 0;
 for(i=0;i<AM_CREDITS;i++)if(s->credit[i].id==ticket){
  if(now-s->credit[i].at>AM_FRESH_MS)return 0;
  for(k=0;k<AM_SAMPLES*2;k++)pcm[k]=frame[32+k];
  *captured_at=s->credit[i].at;s->credit[i].id=0;s->received=sequence;return 1;
 }return 0;
}
#endif
