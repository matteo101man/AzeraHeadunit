#include "lyrics.h"
void gm_lrc_clear(GM_LRC*c){uint32_t i;volatile uint8_t*p=(void*)c;if(c)for(i=0;i<sizeof(*c);i++)p[i]=0;}
static uint32_t lr_fail(GM_LRC*c,uint32_t why){gm_lrc_clear(c);return why;}
static int lr_digit(uint8_t b){return b>='0'&&b<='9';}
static int lr_scalar(const uint8_t*p,uint32_t n,uint32_t*at,uint32_t*out){uint32_t b,v,k,min,i=*at;if(i>=n)return 0;b=p[i++];
 if(b<128){if(!b||(b<32&&b!='\t'&&b!='\r'&&b!='\n'))return 0;*out=b;*at=i;return 1;}
 if(b>=0xc2&&b<=0xdf){k=1;v=b&31;min=128;}else if(b>=0xe0&&b<=0xef){k=2;v=b&15;min=2048;}else if(b>=0xf0&&b<=0xf4){k=3;v=b&7;min=65536;}else return 0;
 if(k>n-i)return 0;while(k--){b=p[i++];if((b&192)!=128)return 0;v=v*64+(b&63);}if(v<min||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return 0;*at=i;*out=v;return 1;
}
static int lr_time(const uint8_t*p,uint32_t end,uint32_t*used,uint32_t*ms){uint32_t i=1,m=0,s,f=0,d=0,factor=100;
 if(end<6||p[0]!='['||!lr_digit(p[i]))return 0;
 while(i<end&&lr_digit(p[i])){if(++d>4)return 0;m=m*10+p[i++]-'0';}
 if(i+3>=end||p[i++]!=':'||!lr_digit(p[i])||!lr_digit(p[i+1]))return 0;s=(p[i]-'0')*10+p[i+1]-'0';i+=2;if(s>=60)return 0;
 if(i<end&&p[i]=='.'){i++;d=0;while(i<end&&lr_digit(p[i])){if(++d>3)return 0;f+=(p[i++]-'0')*factor;factor/=10;}if(!d)return 0;}
 if(i>=end||p[i++]!=']')return 0;*used=i;*ms=(m*60+s)*1000+f;return 1;
}
uint32_t gm_lrc_parse(GM_LRC*c,const uint8_t*p,uint32_t n){uint32_t at=0,v,start,end,i,j,k,times[32],nt,tags,ms,off,units,lineStart;int sign;
 if(!c)return GM_LRC_INVALID;gm_lrc_clear(c);if(!p||n>GM_LRC_BYTES)return GM_LRC_LIMIT;
 /* Validate even metadata and ignored lines, including embedded NULs. */
 while(at<n)if(!lr_scalar(p,n,&at,&v))return lr_fail(c,GM_LRC_INVALID);
 at=n>=3&&p[0]==239&&p[1]==187&&p[2]==191?3:0;
 while(at<n){start=at;while(at<n&&p[at]!='\r'&&p[at]!='\n')at++;end=at;while(at<n&&(p[at]=='\r'||p[at]=='\n'))at++;i=start;
  if(end-i>=9&&p[i]=='['&&p[i+1]=='o'&&p[i+2]=='f'&&p[i+3]=='f'&&p[i+4]=='s'&&p[i+5]=='e'&&p[i+6]=='t'&&p[i+7]==':'){
   i+=8;sign=1;if(i<end&&(p[i]=='-'||p[i]=='+')){if(p[i]=='-')sign=-1;i++;}off=0;j=0;
   while(i<end&&lr_digit(p[i])){if(++j>6)return lr_fail(c,GM_LRC_INVALID);off=off*10+p[i++]-'0';}
   if(!j||off>600000||i+1!=end||p[i]!=']')return lr_fail(c,GM_LRC_INVALID);c->offset=(int32_t)off*sign;continue;
  }
  nt=0;while(i<end&&lr_time(p+i,end-i,&tags,&ms)){if(nt==32)return lr_fail(c,GM_LRC_LIMIT);times[nt++]=ms;i+=tags;}
  if(!nt){if(i+1<end&&p[i]=='['&&lr_digit(p[i+1]))return lr_fail(c,GM_LRC_INVALID);continue;}
  if(c->count+nt>GM_LRC_LINES)return lr_fail(c,GM_LRC_LIMIT);lineStart=c->units;units=0;
  while(i<end){if(!lr_scalar(p,end,&i,&v))return lr_fail(c,GM_LRC_INVALID);if(v=='\t')v=' ';
   k=v>65535?2:1;if(units+k>512||c->units+k+1>GM_LRC_UNITS)return lr_fail(c,GM_LRC_LIMIT);
   if(k==2){v-=65536;c->text[c->units++]=(uint16_t)(0xd800+(v>>10));c->text[c->units++]=(uint16_t)(0xdc00+(v&1023));}else c->text[c->units++]=(uint16_t)v;units+=k;
  }c->text[c->units++]=0;
  for(j=0;j<nt;j++){GM_LRC_LINE line={times[j],(uint16_t)lineStart,(uint16_t)units};k=c->count++;while(k&&c->lines[k-1].ms>line.ms){c->lines[k]=c->lines[k-1];k--;}c->lines[k]=line;}
 }
 return c->count?GM_LRC_OK:GM_LRC_EMPTY;
}
uint32_t gm_lrc_at(const GM_LRC*c,uint32_t position,int32_t advance){uint32_t lo=0,hi,mid;int64_t clock;if(!c||!c->count)return UINT32_MAX;hi=c->count;clock=(int64_t)position+c->offset+advance;if(clock<0)return UINT32_MAX;
 while(lo<hi){mid=lo+(hi-lo)/2;if((int64_t)c->lines[mid].ms<=clock)lo=mid+1;else hi=mid;}return lo?lo-1:UINT32_MAX;
}
const uint16_t*gm_lrc_text(const GM_LRC*c,uint32_t index,uint32_t*units){if(units)*units=0;if(!c||index>=c->count)return 0;if(units)*units=c->lines[index].length;return c->text+c->lines[index].start;}
