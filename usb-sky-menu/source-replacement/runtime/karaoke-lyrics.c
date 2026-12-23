/* See karaoke-lyrics.h. */
#include "karaoke-lyrics.h"
static void kl_zero(void*p,unsigned n){unsigned char*b=p;while(n--)*b++=0;}
/* --- text decoding: next code point (UTF-8, or one Windows-1252 byte) --- */
static const unsigned short kl_cp1252[32]={0x20ac,0x81,0x201a,0x192,0x201e,0x2026,0x2020,0x2021,0x2c6,0x2030,0x160,0x2039,0x152,0x8d,0x17d,0x8f,0x90,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,0x2dc,0x2122,0x161,0x203a,0x153,0x9d,0x17e,0x178};
static int kl_utf8_ok(const unsigned char*p,unsigned n){unsigned i=0;
 while(i<n){unsigned c=p[i],k=c<0x80?0:(c>>5)==6?1:(c>>4)==14?2:(c>>3)==30?3:9,j;if(k==9)return 0;
  for(j=1;j<=k;j++)if(i+j>=n||(p[i+j]&0xc0)!=0x80)return 0;i+=k+1;}return 1;}
static unsigned kl_next(const unsigned char*p,unsigned n,unsigned*i,int utf8){unsigned c=p[*i];
 if(!utf8||c<0x80){(*i)++;return c>=0x80&&c<0xa0?kl_cp1252[c-0x80]:c;}
 if((c>>5)==6&&*i+1<n){c=((c&31)<<6)|(p[*i+1]&63);*i+=2;return c;}
 if((c>>4)==14&&*i+2<n){c=((c&15)<<12)|((p[*i+1]&63)<<6)|(p[*i+2]&63);*i+=3;return c;}
 if(*i+3<n){*i+=4;return '?';}(*i)=n;return '?';}         /* outside the BMP: shown as '?' */
/* Copy a byte range [a,b) as UTF-16 into dst (cap incl. terminator). */
static unsigned kl_copy(unsigned short*dst,unsigned cap,const unsigned char*p,unsigned a,unsigned b,int utf8){unsigned k=0,i=a;
 while(i<b&&k+1<cap){unsigned c=kl_next(p,b,&i,utf8);if(c=='\r'||c=='\n')break;dst[k++]=(unsigned short)c;}dst[k]=0;return k;}
static int kl_is_space(unsigned c){return c==' '||c=='\t';}
static int kl_digit(unsigned char c){return c>='0'&&c<='9';}
/* Signed decimal with optional fraction (',' or '.'), times 'scale'. */
static long kl_number(const unsigned char*p,unsigned a,unsigned b,long scale,int*ok){long v=0,frac=0,div=1;int neg=0,any=0;unsigned i=a;
 while(i<b&&kl_is_space(p[i]))i++;if(i<b&&(p[i]=='-'||p[i]=='+')){neg=p[i]=='-';i++;}
 while(i<b&&kl_digit(p[i])){v=v*10+(p[i]-'0');i++;any=1;if(v>100000000)break;}
 if(i<b&&(p[i]=='.'||p[i]==',')){i++;while(i<b&&kl_digit(p[i])){if(div<100000){frac=frac*10+(p[i]-'0');div*=10;}i++;any=1;}}
 if(ok)*ok=any;v=v*scale+frac*scale/div;return neg?-v:v;}
static int kl_key(const unsigned char*p,unsigned a,unsigned b,const char*key){unsigned i;for(i=0;key[i];i++)if(a+i>=b||((p[a+i]|32)!=key[i]))return 0;return 1;}

static int kl_add_syl(KL_SONG*s,unsigned start,unsigned end,const unsigned char*p,unsigned a,unsigned b,int utf8){KL_SYL*y;unsigned len;
 if(s->nsyl>=KL_MAX_SYL||s->pool_used+(b-a)+1>KL_POOL)return 0;
 y=&s->syl[s->nsyl];y->start=start;y->end=end>start?end:start+1;y->off=(unsigned short)s->pool_used;
 len=kl_copy(s->pool+s->pool_used,KL_POOL-s->pool_used,p,a,b,utf8);y->len=(unsigned short)len;s->pool_used+=len;s->nsyl++;return 1;}
static void kl_close_line(KL_SONG*s,unsigned*first){KL_LINE*l;
 if(s->nsyl==*first||s->nline>=KL_MAX_LINES){*first=s->nsyl;return;}
 l=&s->line[s->nline];l->first=(unsigned short)*first;l->count=(unsigned short)(s->nsyl-*first);
 l->start=s->syl[*first].start;l->end=s->syl[s->nsyl-1].end;
 {unsigned i;for(i=*first;i<s->nsyl;i++)s->syl[i].line=(unsigned short)s->nline;}
 s->nline++;*first=s->nsyl;}

static int kl_ultrastar(KL_SONG*s,const unsigned char*p,unsigned n,int utf8){unsigned i=0,first=0;long bpm=0,gap=0;int ok,player=1,relative=0;long rel_base=0;
 while(i<n){unsigned a=i,b;while(i<n&&p[i]!='\n')i++;b=i;if(i<n)i++;if(b>a&&p[b-1]=='\r')b--;
  if(a>=b)continue;
  if(p[a]=='#'){unsigned c=a+1;while(c<b&&p[c]!=':')c++;if(c>=b)continue;
   if(kl_key(p,a+1,c,"title"))kl_copy(s->title,96,p,c+1,b,utf8);
   else if(kl_key(p,a+1,c,"artist"))kl_copy(s->artist,96,p,c+1,b,utf8);
   else if(kl_key(p,a+1,c,"mp3")||kl_key(p,a+1,c,"audio"))kl_copy(s->audio,128,p,c+1,b,utf8);
   else if(kl_key(p,a+1,c,"bpm"))bpm=kl_number(p,c+1,b,1000,&ok);
   else if(kl_key(p,a+1,c,"gap"))gap=kl_number(p,c+1,b,1,&ok);
   else if(kl_key(p,a+1,c,"relative"))relative=(c+1<b&&(p[c+1]|32)=='y');
   continue;}
  if(p[a]=='E')break;
  if(p[a]=='P'){player=(a+1<b&&p[a+1]=='2')?2:1;continue;}
  if(player!=1||bpm<=0)continue;
  if(p[a]=='-'){long beat=kl_number(p,a+1,b,1,&ok);kl_close_line(s,&first);
   if(relative&&ok){unsigned c=a+1;while(c<b&&kl_is_space(p[c]))c++;while(c<b&&!kl_is_space(p[c]))c++;
    {long second=kl_number(p,c,b,1,&ok);rel_base+=ok?second:beat;}}continue;}
  if(p[a]==':'||p[a]=='*'||p[a]=='F'||p[a]=='R'||p[a]=='G'){unsigned c=a+1,f[3],k;long beat,len;
   for(k=0;k<3;k++){while(c<b&&kl_is_space(p[c]))c++;f[k]=c;while(c<b&&!kl_is_space(p[c]))c++;}
   if(c<b)c++;                                           /* one separator; the rest (leading space too) is the syllable */
   beat=kl_number(p,f[0],b,1,&ok);if(!ok)continue;len=kl_number(p,f[1],b,1,&ok);if(!ok||len<0)continue;beat+=rel_base;
   {long long st=gap+(long long)beat*15000000LL/bpm,en=gap+(long long)(beat+len)*15000000LL/bpm;   /* 64-bit: beat*1.5e7 overflows 32 bits */
    kl_add_syl(s,st>0?(unsigned)st:0,en>0?(unsigned)en:0,p,c,b,utf8);}}
 }
 kl_close_line(s,&first);return s->nline>0;}

/* "mm:ss.xx" at p[a..] -> ms; *used = bytes consumed; 0 if not a time. */
static int kl_time(const unsigned char*p,unsigned a,unsigned b,unsigned*ms,unsigned*used){unsigned i=a,m=0,sec=0,f=0,fd=0;
 if(i>=b||!kl_digit(p[i]))return 0;while(i<b&&kl_digit(p[i])){m=m*10+(p[i]-'0');i++;}
 if(i>=b||p[i]!=':')return 0;i++;if(i>=b||!kl_digit(p[i]))return 0;while(i<b&&kl_digit(p[i])){sec=sec*10+(p[i]-'0');i++;}
 if(i<b&&(p[i]=='.'||p[i]==':')){i++;while(i<b&&kl_digit(p[i])){if(fd<3){f=f*10+(p[i]-'0');fd++;}i++;}}
 while(fd<3){f*=10;fd++;}*ms=(m*60+sec)*1000+f;*used=i-a;return 1;}
static int kl_lrc(KL_SONG*s,const unsigned char*p,unsigned n,int utf8){unsigned i=0;long offset=0;unsigned k,brk[256],nbrk=0;
 /* first pass: tags and [time] lines, kept in file order; sorted afterwards */
 while(i<n){unsigned a=i,b,stamps[8],ns=0,t,used,q;while(i<n&&p[i]!='\n')i++;b=i;if(i<n)i++;if(b>a&&p[b-1]=='\r')b--;
  q=a;while(q<b&&p[q]=='['){unsigned c=q+1;while(c<b&&p[c]!=']')c++;if(c>=b)break;
   if(kl_time(p,q+1,c,&t,&used)&&q+1+used==c){if(ns<8)stamps[ns++]=t;}
   else if(kl_key(p,q+1,c,"ti:"))kl_copy(s->title,96,p,q+4,c,utf8);
   else if(kl_key(p,q+1,c,"ar:"))kl_copy(s->artist,96,p,q+4,c,utf8);
   else if(kl_key(p,q+1,c,"offset:"))offset=kl_number(p,q+8,c,1,0);
   q=c+1;}
  while(q<b&&kl_is_space(p[q]))q++;
  while(b>q&&kl_is_space(p[b-1]))b--;
  if(ns&&q==b){for(k=0;k<ns&&nbrk<256;k++)brk[nbrk++]=stamps[k];continue;}
  for(k=0;k<ns;k++){unsigned first=s->nsyl,c=q,word_start=stamps[k],pending=q;int enhanced=0;
   long delta=(long)stamps[k]-(long)stamps[0];
   while(c<b){if(p[c]=='<'){unsigned e=c+1;while(e<b&&p[e]!='>')e++;
     if(e<b&&kl_time(p,c+1,e,&t,&used)&&c+1+used==e){
      long st=(long)t+delta;unsigned adj=st>0?(unsigned)st:0;
      if(c>pending)kl_add_syl(s,word_start,adj,p,pending,c,utf8);
      word_start=adj;pending=e+1;c=e+1;enhanced=1;continue;}}
    c++;}
   if(b>pending)kl_add_syl(s,word_start,word_start,p,pending,b,utf8);   /* end fixed below */
   if(s->nsyl>first){kl_close_line(s,&first);(void)enhanced;}}
 }
 if(!s->nline)return 0;
 /* apply offset (positive = lyrics earlier), sort lines by start (insertion; lines are few) */
 for(k=0;k<s->nsyl;k++){long a=(long)s->syl[k].start-offset,e=(long)s->syl[k].end-offset;s->syl[k].start=a>0?(unsigned)a:0;s->syl[k].end=e>0?(unsigned)e:0;}
 for(k=0;k<nbrk;k++){long a=(long)brk[k]-offset;brk[k]=a>0?(unsigned)a:0;}
 for(k=0;k<s->nline;k++){s->line[k].start=s->syl[s->line[k].first].start;}
 for(k=1;k<s->nline;k++){KL_LINE l=s->line[k];unsigned j=k;while(j>0&&s->line[j-1].start>l.start){s->line[j]=s->line[j-1];j--;}s->line[j]=l;}
 /* syllable ends: next syllable in the line; last syllable -> explicit blank break or next line start.
  * No artificial 5.2 s cap: normal lines run to the next line or explicit blank break; only huge
  * un-marked instrumental gaps (> 12 s) or an open-ended final line use an estimated vocal duration. */
 for(k=0;k<s->nline;k++){KL_LINE*l=&s->line[k];unsigned j,m,last=l->first+l->count-1,chars=0,has_brk=0,brk_t=0,next;
  unsigned limit_next=k+1<s->nline?s->line[k+1].start:0xffffffffu;
  int in_tr=0;
  for(j=l->first;j<=last;j++){unsigned ci;
   for(ci=0;ci<s->syl[j].len;ci++){unsigned short ch=s->pool[s->syl[j].off+ci];
    if(ch=='{')in_tr=1;else if(ch=='}')in_tr=0;else if(!in_tr)chars++;}}
  for(m=0;m<nbrk;m++)if(brk[m]>l->start&&brk[m]<=limit_next&&(!has_brk||brk[m]<brk_t)){has_brk=1;brk_t=brk[m];}
  if(k+1<s->nline){
   next=has_brk?brk_t:s->line[k+1].start;
   if(next>l->start+12000u){
    unsigned est_end;
    if(l->count>1){
     unsigned s_end=s->syl[last].start+1500u;
     est_end=s_end>l->start+6000u?s_end:l->start+6000u;
    }else{
     unsigned est=chars*190u+1800u;
     if(est<6000u)est=6000u;if(est>11000u)est=11000u;
     est_end=l->start+est;
    }
    if(est_end<next)next=est_end;
   }
  }else{
   if(has_brk){
    next=brk_t;
    if(next>l->start+12000u){
     unsigned est_end;
     if(l->count>1){
      unsigned s_end=s->syl[last].start+1500u;
      est_end=s_end>l->start+6000u?s_end:l->start+6000u;
     }else{
      unsigned est=chars*190u+1800u;
      if(est<6000u)est=6000u;if(est>11000u)est=11000u;
      est_end=l->start+est;
     }
     if(est_end<next)next=est_end;
    }
   }else{
    if(l->count>1){
     unsigned s_end=s->syl[last].start+1500u;
     next=s_end>l->start+4500u?s_end:l->start+4500u;
    }else{
     unsigned est=chars*190u+1800u;
     if(est<4500u)est=4500u;if(est>8000u)est=8000u;
     next=l->start+est;
    }
   }
  }
  for(j=l->first;j<last;j++){unsigned e=s->syl[j+1].start;if(s->syl[j].end<=s->syl[j].start+1||s->syl[j].end>e)s->syl[j].end=e>s->syl[j].start?e:s->syl[j].start+1;}
  if(s->syl[last].end<=s->syl[last].start+1)   /* placeholder from kl_add_syl: open-ended */s->syl[last].end=next>s->syl[last].start?next:s->syl[last].start+1500;
  l->end=s->syl[last].end;for(j=l->first;j<=last;j++)s->syl[j].line=(unsigned short)k;}
 return 1;}

int kl_parse(KL_SONG*s,const unsigned char*p,unsigned n,int hint){int utf8,kind;unsigned i;
 kl_zero(s,sizeof*s);if(!p||!n)return 0;
 if(n>=3&&p[0]==0xef&&p[1]==0xbb&&p[2]==0xbf){p+=3;n-=3;}
 utf8=kl_utf8_ok(p,n);kind=hint;
 if(kind==KL_NONE){for(i=0;i<n&&i<4096;i++)if(p[i]=='#'&&(i==0||p[i-1]=='\n')){kind=KL_ULTRASTAR;break;}if(!kind)kind=KL_LRC;}
 s->kind=kind;
 if(!(kind==KL_ULTRASTAR?kl_ultrastar(s,p,n,utf8):kl_lrc(s,p,n,utf8)))return 0;
 s->duration_ms=s->line[s->nline-1].end;return 1;}
int kl_line_at_ex(const KL_SONG*s,unsigned t,unsigned lead_ms,unsigned hold_ms){unsigned lo=0,hi;
 if(!s||!s->nline)return -1;
 if(t<s->line[0].start)return (lead_ms>0&&s->line[0].start-t<=lead_ms)?0:-1;
 hi=s->nline;
 while(hi-lo>1){unsigned mid=(lo+hi)/2;if(s->line[mid].start<=t)lo=mid;else hi=mid;}
 if(t<=s->line[lo].end||t-s->line[lo].end<=hold_ms)return (int)lo;
 if(lo+1<s->nline&&lead_ms>0&&s->line[lo+1].start>t&&s->line[lo+1].start-t<=lead_ms)return (int)lo+1;
 return -1;}
int kl_line_at(const KL_SONG*s,unsigned t){return kl_line_at_ex(s,t,2500u,300u);}
int kl_syl_progress(const KL_SONG*s,unsigned i,unsigned t){const KL_SYL*y=&s->syl[i];
 if(t<=y->start)return 0;if(t>=y->end)return 256;return (int)((t-y->start)*256u/(y->end-y->start));}
int kl_header(const unsigned char*p,unsigned n,unsigned short*title,unsigned short*artist,unsigned short*audio,unsigned cap){static KL_SONG*unused;unsigned i=0;int utf8;
 (void)unused;title[0]=artist[0]=audio[0]=0;if(n>=3&&p[0]==0xef&&p[1]==0xbb&&p[2]==0xbf){p+=3;n-=3;}
 if(n>16384)n=16384;utf8=kl_utf8_ok(p,n);
 while(i<n){unsigned a=i,b,c;while(i<n&&p[i]!='\n')i++;b=i;if(i<n)i++;if(b>a&&p[b-1]=='\r')b--;
  if(a<b&&p[a]=='#'){c=a+1;while(c<b&&p[c]!=':')c++;if(c>=b)continue;
   if(kl_key(p,a+1,c,"title"))kl_copy(title,cap,p,c+1,b,utf8);else if(kl_key(p,a+1,c,"artist"))kl_copy(artist,cap,p,c+1,b,utf8);
   else if(kl_key(p,a+1,c,"mp3")||kl_key(p,a+1,c,"audio"))kl_copy(audio,cap,p,c+1,b,utf8);}
  else if(a<b&&p[a]=='['){c=a+1;while(c<b&&p[c]!=']')c++;
   if(c<b&&kl_key(p,a+1,c,"ti:"))kl_copy(title,cap,p,a+4,c,utf8);else if(c<b&&kl_key(p,a+1,c,"ar:"))kl_copy(artist,cap,p,a+4,c,utf8);}
  else if(a<b&&p[a]!='#'&&title[0])break;}
 return title[0]!=0;}
