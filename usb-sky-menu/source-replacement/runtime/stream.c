#include "stream.h"
void gm_stream_reset(GM_STREAM*s){GM_U32 i;GM_U8*p=(GM_U8*)s;for(i=0;i<sizeof *s;i++)p[i]=0;}
int gm_stream_byte(GM_STREAM*s,GM_U8 b){
 if(s->fault)return -1;
 if(s->used>=GM_MAX_PACKET){s->fault=1;return -1;}
 s->packet[s->used++]=b;
 if(s->used==2){
  if(!b){s->fault=1;return -1;}
  s->needed=(GM_U32)b+2;
 }
 if(s->needed&&s->used==s->needed){
  /* Keep needed and packet available until the consumer copies/decodes them.
   * The next packet's second byte replaces needed before it is consulted. */
  s->used=0;s->completed++;return 1;
 }
 return 0;
}
