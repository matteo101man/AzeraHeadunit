#include "nav-voice.h"
void gm_nav_voice_reset(GM_NAV_VOICE*s,GM_U32 session){GM_U8*p=(GM_U8*)s;GM_U32 n=sizeof *s;while(n--)*p++=0;s->session=session;}
GM_U32 gm_nav_voice_admit(GM_NAV_VOICE*s,GM_U32 tag,const void*data,GM_U32 n,int authenticated){
 const GM_U8*p=data;GM_NAV_VOICE_REQUEST*q;GM_U32 i;
 if(!s||!p||tag||n!=GM_NAV_VOICE_FRAME)return GM_INVALID;
 /* Original HMA2Navi 1FF4C and 49D34 send this exact fixed-size COPYDATA.
  * The zero second byte is intentional; do not apply MCU length parsing. */
 if(p[0]!=0x60||p[1]!=0||p[2]!=0xfc||p[3]!=0xb1)return GM_INVALID;
 if(!authenticated||!s->session)return GM_REJECTED;
 if(s->count>=GM_NAV_VOICE_QUEUE)return GM_BUSY;
 if(s->sequence==0xffffffffu)return GM_REJECTED;
 q=&s->queue[(s->head+s->count)%GM_NAV_VOICE_QUEUE];
 q->session=s->session;q->sequence=++s->sequence;
 for(i=0;i<GM_NAV_VOICE_BODY;i++)q->body[i]=p[i+4];s->count++;return GM_ACCEPTED;
}
GM_U32 gm_nav_voice_take(GM_NAV_VOICE*s,GM_NAV_VOICE_REQUEST*out){
 if(!s||!out)return GM_INVALID;if(!s->session||!s->count)return GM_UNAVAILABLE;
 *out=s->queue[s->head];s->head=(s->head+1)%GM_NAV_VOICE_QUEUE;s->count--;return GM_OK;
}
void gm_nav_voice_disconnect(GM_NAV_VOICE*s){if(s)gm_nav_voice_reset(s,0);}
