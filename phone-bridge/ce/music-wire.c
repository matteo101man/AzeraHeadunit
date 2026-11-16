#include "music-wire.h"
static uint32_t mw_get(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void mw_put(uint8_t*p,uint32_t v){uint32_t i;for(i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
void gm_music_clear(GM_MUSIC_CLIENT*c){uint32_t i;if(c){volatile uint8_t*p=(void*)c;for(i=0;i<sizeof(*c);i++)p[i]=0;}}
static uint32_t mw_header(uint8_t*out,uint32_t kind,GM_MUSIC_CLIENT*c,uint32_t position,uint32_t frames,uint32_t bytes){uint32_t v[9]={0x314c5a41,kind,c->epoch,c->sequence,position,frames,16000,1,bytes},i;for(i=0;i<9;i++)mw_put(out+i*4,v[i]);return 36+bytes;}
uint32_t gm_music_begin(GM_MUSIC_CLIENT*c,uint32_t epoch,uint32_t position,uint8_t*out){if(!c||!out||!epoch||position>86400000)return 0;gm_music_clear(c);c->epoch=epoch;c->start_ms=position;mw_header(out,1,c,position,0,0);c->sequence=1;return 36;}
uint32_t gm_music_pcm(GM_MUSIC_CLIENT*c,uint32_t epoch,uint32_t position,const uint8_t*pcm,uint32_t frames,uint8_t*out,uint32_t capacity){uint32_t i,expected,bytes;
 if(!c||!out||!pcm||!frames||frames>16000||capacity<36+frames*2||!c->epoch||c->epoch!=epoch||!c->ready||c->ended||c->failed||c->sequence==UINT32_MAX||c->samples>1382400000u-frames)return 0;
 expected=c->start_ms+(uint32_t)((uint64_t)c->samples*1000/16000);if(position>86400000||position+2<expected||expected+2<position){gm_music_clear(c);return 0;}
 bytes=frames*2;mw_header(out,2,c,position,frames,bytes);for(i=0;i<bytes;i++)out[36+i]=pcm[i];c->samples+=frames;c->sequence++;return 36+bytes;
}
uint32_t gm_music_end(GM_MUSIC_CLIENT*c,uint32_t epoch,uint8_t*out){uint32_t position;if(!c||!out||!epoch||c->epoch!=epoch||c->failed||c->ended||c->sequence==UINT32_MAX)return 0;position=c->start_ms+(uint32_t)((uint64_t)c->samples*1000/16000);if(position>86400000)return 0;mw_header(out,3,c,position,0,0);c->sequence++;c->ended=1;c->ready=0;return 36;}
/* Strict UTF-8, no embedded NUL/control, overlong or surrogate codepoints.
 * Decode into a temporary buffer so malformed text never partly replaces UI. */
static int mw_text(const uint8_t*p,uint32_t n,uint16_t*out,uint32_t*units){uint32_t i=0,k=0,a,b,need,min,j;while(i<n){a=p[i++];need=0;min=0;if(a>=0xc2&&a<=0xdf){a&=31;need=1;min=0x80;}else if(a>=0xe0&&a<=0xef){a&=15;need=2;min=0x800;}else if(a>=0xf0&&a<=0xf4){a&=7;need=3;min=0x10000;}else if(a>=0x80)return 0;if(i+need>n)return 0;for(j=0;j<need;j++){b=p[i++];if((b&0xc0)!=0x80)return 0;a=(a<<6)|(b&63);}if(a<min||a>0x10ffff||(a>=0xd800&&a<=0xdfff)||a<32||(a>=0x7f&&a<0xa0))return 0;if(a>0xffff){a-=0x10000;out[k++]=(uint16_t)(0xd800+(a>>10));out[k++]=(uint16_t)(0xdc00+(a&1023));}else out[k++]=(uint16_t)a;}out[k]=0;*units=k;return 1;}
int gm_music_reply(GM_MUSIC_CLIENT*c,const uint8_t*p,uint32_t bytes){uint32_t kind,seq,pos,flags,n,units,i;uint16_t text[2049];
 if(!c||!p||!c->epoch||c->failed)return 0;if(!bytes)return 1;
 if(bytes<36||bytes>36+GM_MUSIC_TEXT_MAX)goto bad;
 kind=mw_get(p+4);seq=mw_get(p+12);pos=mw_get(p+16);flags=mw_get(p+28);n=mw_get(p+32);
 if(mw_get(p)!=0x314c5a41||mw_get(p+8)!=c->epoch||!seq||c->reply_sequence==UINT32_MAX||seq!=c->reply_sequence+1||pos>86400000||mw_get(p+20)||mw_get(p+24)||n!=bytes-36||!mw_text(p+36,n,text,&units))goto bad;
 if(kind==4){if(flags>3)goto bad;c->ready=flags==1&&!c->ended;if(flags==2||flags==3){c->ended=1;c->ready=0;}}
 else if(kind==5){if(flags>1||pos<c->start_ms||pos>c->start_ms+(uint32_t)((uint64_t)c->samples*1000/16000)+250)goto bad;for(i=0;i<=units;i++)c->text[i]=text[i];c->text_units=units;c->text_ms=pos;c->complete=flags;}
 else goto bad;c->reply_sequence=seq;return 1;
bad:gm_music_clear(c);c->failed=1;return 0;
}
