#include "speech-body.h"
#include "speech-tables.h"
static GM_U32 gm_body_u32(const GM_U8*p){return (GM_U32)p[0]|((GM_U32)p[1]<<8)|((GM_U32)p[2]<<16)|((GM_U32)p[3]<<24);}
static void gm_body_copy(GM_U8*d,const GM_U8*s,GM_U32 n){while(n--)*d++=*s++;}
GM_U32 gm_speech_header(const GM_U8*p,GM_U32 n,GM_SPEECH_HEADER*out){GM_SPEECH_HEADER h;
 if(!p||!out||n!=GM_NAV_VOICE_BODY)return GM_INVALID;
 h.type=gm_body_u32(p);h.priority=gm_body_u32(p+4);h.count=gm_body_u32(p+8);
 if(h.type>3)return GM_UNAVAILABLE;
 if(h.type==0&&h.count>GM_SPEECH_RECORDS)return GM_INVALID;
 *out=h;return GM_OK;
}
static int gm_body_text_valid(const GM_U8*p){GM_U32 i;
 for(i=0;i<GM_SPEECH_TEXT;i+=2){GM_U32 c=(GM_U32)p[i]|((GM_U32)p[i+1]<<8);
  if(!c)return 1;if(c>=0xd800&&c<=0xdfff)return 0;
 }return 0;
}
static int gm_body_phonemes_valid(const GM_U8*p){GM_U32 i;for(i=0;i<GM_SPEECH_PHONEMES;i++)if(!p[i])return 1;return 0;}
GM_U32 gm_speech_record(const GM_U8*p,GM_U32 n,GM_U32 index,GM_SPEECH_RECORD*out){GM_SPEECH_HEADER h;GM_SPEECH_RECORD r;const GM_U8*q;GM_U32 i,result;
 if(!out)return GM_INVALID;result=gm_speech_header(p,n,&h);if(result!=GM_OK)return result;
 if(h.type!=0)return GM_UNAVAILABLE;if(index>=h.count)return GM_INVALID;
 q=p+12+index*556;r.variables=gm_body_u32(q);r.message=gm_body_u32(q+4);r.submessage=gm_body_u32(q+8);
 if(r.variables>GM_SPEECH_VARIABLES)return GM_INVALID;
 for(i=0;i<GM_SPEECH_VARIABLES;i++){
  gm_body_copy(r.text[i],q+12+i*100,100);gm_body_copy(r.phonemes[i],q+312+i*81,81);
  if(i<r.variables&&(!gm_body_text_valid(r.text[i])||!gm_body_phonemes_valid(r.phonemes[i])))return GM_INVALID;
 }
 /* Explicit byte copy avoids dependence on structure tail padding. */
 gm_body_copy((GM_U8*)out,(const GM_U8*)&r,12+300+243);return GM_OK;
}
GM_U32 gm_speech_utf8(const GM_U8*p,GM_U8*out,GM_U32*bytes){GM_U8 text[GM_SPEECH_RENDERED];GM_U32 i,c,n=0,need;
 if(!p||!out||!bytes)return GM_INVALID;
 for(i=0;i<GM_SPEECH_TEXT;i+=2){c=(GM_U32)p[i]|((GM_U32)p[i+1]<<8);
  if(!c){text[n]=0;gm_body_copy(out,text,n+1);*bytes=n+1;return GM_OK;}
  if(c>=0xd800&&c<=0xdfff)return GM_INVALID;
  need=c<0x80?1:c<0x800?2:3;if(n+need>=GM_SPEECH_RENDERED)return GM_INVALID;
  if(need==1)text[n++]=(GM_U8)c;
  else if(need==2){text[n++]=(GM_U8)(0xc0|(c>>6));text[n++]=(GM_U8)(0x80|(c&63));}
  else{text[n++]=(GM_U8)(0xe0|(c>>12));text[n++]=(GM_U8)(0x80|((c>>6)&63));text[n++]=(GM_U8)(0x80|(c&63));}
 }return GM_INVALID;
}
static GM_U32 gm_body_strlen(const char*p){GM_U32 n=0;while(p[n])n++;return n;}
static int gm_body_append(GM_U8*p,GM_U32*n,const char*s){GM_U32 m=gm_body_strlen(s);if(*n+m>=GM_SPEECH_RENDERED)return 0;gm_body_copy(p+*n,(const GM_U8*)s,m);*n+=m;return 1;}
GM_U32 gm_speech_phonemes(const GM_U8*p,GM_U32 language,GM_U8*out,GM_U32*bytes){const GM_PHONEME_MAP*map;GM_U8 text[GM_SPEECH_RENDERED];GM_U32 length=0,n=0,i,j,m;int match;
 if(!p||!out||!bytes)return GM_INVALID;
 while(length<GM_SPEECH_PHONEMES&&p[length])length++;
 if(length==GM_SPEECH_PHONEMES)return GM_INVALID;
 map=language==2?gm_phoneme_frc:language==3?gm_phoneme_spm:gm_phoneme_enu;
 if(!gm_body_append(text,&n,gm_phoneme_prefix))return GM_INVALID;
 for(i=0;i<length;){match=0;
  for(j=0;map[j].from;j++){m=gm_body_strlen(map[j].from);if(m>length-i)continue;
   {GM_U32 k;for(k=0;k<m&&p[i+k]==(GM_U8)map[j].from[k];k++);if(k!=m)continue;}
   if(!gm_body_append(text,&n,map[j].to))return GM_INVALID;
   i+=m;match=1;break;
  }
  if(!match)return GM_UNAVAILABLE;
 }
 if(!gm_body_append(text,&n,gm_phoneme_suffix))return GM_INVALID;
 text[n]=0;gm_body_copy(out,text,n+1);*bytes=n+1;return GM_OK;
}
GM_U32 gm_speech_tone(const GM_U8*p,GM_U32 n,GM_U8*out){GM_SPEECH_HEADER h;GM_U32 result,kind;
 if(!out)return GM_INVALID;result=gm_speech_header(p,n,&h);if(result!=GM_OK)return result;
 if(h.type!=2)return GM_UNAVAILABLE;kind=gm_body_u32(p+16);
 gm_body_copy(out,(const GM_U8*)"<navi1>",8);out[5]=(GM_U8)(kind==1?'2':kind==2?'3':kind==3?'6':'1');return GM_OK;
}
