/* Host test for runtime/karaoke-lyrics.c (UltraStar + LRC parsing and timing). */
#include <stdio.h>
#include <string.h>
#include "../runtime/karaoke-lyrics.c"
static int bad,n;static KL_SONG s;
static void ok(const char*name,int c){n++;if(!c){printf("FAIL %s\n",name);bad++;}}
static int text_is(unsigned i,const char*want){unsigned k;for(k=0;want[k];k++)if(k>=s.syl[i].len||s.pool[s.syl[i].off+k]!=(unsigned char)want[k])return 0;return k==s.syl[i].len;}
int main(void){
 const char*us="#TITLE:Twinkle Twinkle\r\n#ARTIST:Traditional\r\n#MP3:twinkle.mp3\r\n#BPM:150,00\r\n#GAP:1000\r\n"
  ": 0 2 60 Twin\r\n: 2 2 60 kle \r\n* 4 4 67 star\r\n- 10\r\n: 12 2 69  How\r\nF 14 2 0  I\r\nP2\r\n: 14 2 50 nope\r\nP1\r\n: 16 2 67  won\r\nE\r\n: 99 1 1 ignored\r\n";
 const char*lrc="[ti:Song]\n[ar:Someone]\n[offset:100]\n[00:05.00]second line\n[00:01.00][00:20.00]repeated\n[00:10.50]<00:10.50>en<00:11.00>han<00:11.50>ced <00:12.00>end\n";
 unsigned short t[96],a[96],au[128];
 ok("UltraStar parses",kl_parse(&s,(const unsigned char*)us,(unsigned)strlen(us),KL_NONE)&&s.kind==KL_ULTRASTAR);
 ok("title/artist/audio",s.title[0]=='T'&&s.artist[0]=='T'&&s.audio[0]=='t');
 ok("two lines, P2 skipped, after E ignored",s.nline==2&&s.nsyl==6);
 /* BPM 150 -> 100 ms per beat; GAP 1000 */
 ok("beat 0 at GAP",s.syl[0].start==1000&&s.syl[0].end==1200);
 ok("golden note timing",s.syl[2].start==1400&&s.syl[2].end==1800);
 ok("syllable keeps its leading space",text_is(3," How")&&text_is(1,"kle "));
 ok("line 2 starts at beat 12",s.line[1].start==2200&&s.line[1].first==3);
 ok("line at time",kl_line_at(&s,1300)==0&&kl_line_at(&s,2300)==1&&kl_line_at(&s,0)==0);
 ok("wipe progress",kl_syl_progress(&s,0,1100)==128&&kl_syl_progress(&s,0,900)==0&&kl_syl_progress(&s,0,5000)==256);
 { char big[64*1024];unsigned len=0,i;len+=sprintf(big+len,"#TITLE:Long\n#ARTIST:X\n#BPM:300\n#GAP:0\n");
   for(i=0;i<1500;i++)len+=sprintf(big+len,": %u 1 60 la\n%s",i*4,i%8==7?"- 0\n":"");
   ok("long song: late beats do not overflow",kl_parse(&s,(const unsigned char*)big,len,KL_NONE)&&s.syl[1499].start==1499u*4*50);}
 ok("LRC parses",kl_parse(&s,(const unsigned char*)lrc,(unsigned)strlen(lrc),KL_NONE)&&s.kind==KL_LRC);
 ok("LRC lines sorted, repeated stamp duplicated",s.nline==4&&s.line[0].start==900&&s.line[1].start==4900&&s.line[3].start==19900);
 ok("enhanced words split",s.line[2].count==4);
 { unsigned f=s.line[2].first;ok("enhanced word times (offset applied)",s.syl[f].start==10400&&s.syl[f].end==10900&&s.syl[f+3].start==11900);}
 ok("plain line ends at next line",s.syl[s.line[0].first].end==s.line[1].start);
 ok("LRC title",s.title[0]=='S'&&s.artist[0]=='S');
 { const char*brk_lrc="[00:05.00] First phrase \n[00:07.25] \n[00:18.00] After solo\n[00:21.50]\n";
   ok("LRC break lines cap previous line and trim spaces",kl_parse(&s,(const unsigned char*)brk_lrc,(unsigned)strlen(brk_lrc),KL_LRC)&&s.nline==2&&text_is(0,"First phrase")&&s.line[0].end==7250&&s.line[1].end==21500&&kl_line_at(&s,8000)==1);}
 { const unsigned char cp[]="#TITLE:Caf\xe9\n#ARTIST:A\n#BPM:100\n: 0 1 1 x\n";kl_parse(&s,cp,sizeof cp-1,KL_NONE);ok("Windows-1252 fallback",s.title[3]==0xe9);}
 { const unsigned char u8[]="\xef\xbb\xbf#TITLE:Caf\xc3\xa9\n#ARTIST:A\n#BPM:100\n: 0 1 1 x\n";kl_parse(&s,u8,sizeof u8-1,KL_NONE);ok("UTF-8 with BOM",s.title[3]==0xe9&&s.title[4]==0);}
 ok("header-only read",kl_header((const unsigned char*)us,(unsigned)strlen(us),t,a,au,96)&&t[0]=='T'&&au[0]=='t');
 ok("garbage rejected",!kl_parse(&s,(const unsigned char*)"hello\nworld\n",12,KL_NONE));
 { unsigned char junk[3000];unsigned i;for(i=0;i<sizeof junk;i++)junk[i]=(unsigned char)(i*37+11);kl_parse(&s,junk,sizeof junk,KL_ULTRASTAR);kl_parse(&s,junk,sizeof junk,KL_LRC);ok("random bytes do not crash",1);}
 printf("%d checks, %d failures\n",n,bad);return bad?1:0;}
