#include "../runtime/lyrics.c"
static GM_LRC lyrics;static uint32_t checks;
#define CHECK(x) do{checks++;if(!(x))return __LINE__;}while(0)
static uint32_t parse(const char*s){uint32_t n=0;while(s[n])n++;return gm_lrc_parse(&lyrics,(const uint8_t*)s,n);}
uint32_t Run(void){uint32_t n;const uint16_t*p;static const uint8_t bad[]={ '[','0','0',':','0','0',']',0xc0,0x80 };
 CHECK(parse("\xef\xbb\xbf[ar:Own fixture]\r\n[00:03.125]Third\r\n[00:01][00:02.50]Repeat\n[offset:+100]\n[00:04]\n")==0);
 CHECK(lyrics.count==4&&lyrics.offset==100);CHECK(gm_lrc_at(&lyrics,899,0)==UINT32_MAX);CHECK(gm_lrc_at(&lyrics,900,0)==0);
 CHECK(gm_lrc_at(&lyrics,2400,0)==1);CHECK(gm_lrc_at(&lyrics,3024,0)==1);CHECK(gm_lrc_at(&lyrics,3025,0)==2);
 p=gm_lrc_text(&lyrics,0,&n);CHECK(p&&n==6&&p[0]=='R');CHECK(gm_lrc_text(&lyrics,3,&n)&&n==0);
 /* Playback clock is supplied each time: pause stays put; seeks move both ways. */
 CHECK(gm_lrc_at(&lyrics,3500,0)==2);CHECK(gm_lrc_at(&lyrics,3500,0)==2);CHECK(gm_lrc_at(&lyrics,1000,0)==0);CHECK(gm_lrc_at(&lyrics,5000,0)==3);
 CHECK(gm_lrc_at(&lyrics,1000,-500)==UINT32_MAX);CHECK(gm_lrc_at(&lyrics,0,900)==0);
 CHECK(parse("[00:01]One\n[00:01]Two\n")==0&&gm_lrc_at(&lyrics,1000,0)==1);
 CHECK(parse("[00:01]\xe9\x9f\xb3\xf0\x9f\x8e\xb5\n")==0);p=gm_lrc_text(&lyrics,0,&n);CHECK(n==3&&p[0]==0x97f3&&p[1]==0xd83c&&p[2]==0xdfb5);
 CHECK(gm_lrc_parse(&lyrics,bad,sizeof bad)==GM_LRC_INVALID&&lyrics.count==0&&lyrics.units==0);
 CHECK(parse("[00:61]Bad")==GM_LRC_INVALID);CHECK(parse("[00:01.1234]Bad")==GM_LRC_INVALID);CHECK(parse("[offset:700000]\n[00:01]Bad")==GM_LRC_INVALID);
 CHECK(parse("[ti:No timed lyrics]\n")==GM_LRC_EMPTY&&lyrics.count==0);CHECK(parse("[00:00]New song")==0&&gm_lrc_at(&lyrics,0,0)==0);
 gm_lrc_clear(&lyrics);CHECK(lyrics.count==0&&lyrics.units==0&&lyrics.text[0]==0);return 0;
}
uint32_t Count(void){return checks;}
