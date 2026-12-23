/* ARM harness for runtime/cloud-sched.c (validate-cloud-sched.py): the
 * cloud/API.md "G Market" limits row, run as the shipped code. */
#include "../runtime/cloud-sched.c"
static GC_U32 checks;
#define CHECK(x) do{checks++;if(!(x))return __LINE__;}while(0)
#define MIN 60000u
#define HOUR 3600000u
static GC_SCHED s;
GC_U32 Run(void){GC_U32 t=5000,i,expect;
 /* offline: nothing at all */
 gc_init(&s);for(i=0;i<GC_JOBS;i++)CHECK(!gc_due(&s,(int)i,t,0,7));CHECK(!gc_voice_allowed(&s,t,0,1));
 /* first run when online: periodic jobs due at once */
 CHECK(gc_due(&s,GC_TIME,t,1,0)&&gc_due(&s,GC_WEATHER,t,1,0)&&gc_due(&s,GC_UPDATE,t,1,0));
 /* time >= 1 h */
 gc_begin(&s,GC_TIME,t,0,1);CHECK(gc_end(&s,GC_TIME,t+200,200,1,0));
 CHECK(!gc_due(&s,GC_TIME,t+HOUR-1,1,0)&&gc_due(&s,GC_TIME,t+HOUR,1,0));
 /* weather >= 15 min */
 gc_begin(&s,GC_WEATHER,t,0,1);gc_end(&s,GC_WEATHER,t+100,200,1,0);
 CHECK(!gc_due(&s,GC_WEATHER,t+15*MIN-1,1,0)&&gc_due(&s,GC_WEATHER,t+15*MIN,1,0));
 /* update check >= 6 h */
 gc_begin(&s,GC_UPDATE,t,0,1);gc_end(&s,GC_UPDATE,t+100,200,1,0);
 CHECK(!gc_due(&s,GC_UPDATE,t+6*HOUR-1,1,0)&&gc_due(&s,GC_UPDATE,t+6*HOUR,1,0));
 /* lyrics and art: once per song, a 404 ("none found") is a normal answer and no error */
 CHECK(gc_due(&s,GC_LYRICS,t,1,0x55)&&!gc_due(&s,GC_LYRICS,t,1,0));
 gc_begin(&s,GC_LYRICS,t,0x55,1);CHECK(gc_end(&s,GC_LYRICS,t+10,404,1,0)&&!s.resting);
 CHECK(!gc_due(&s,GC_LYRICS,t+10*HOUR,1,0x55)&&gc_due(&s,GC_LYRICS,t+20,1,0x77));
 gc_begin(&s,GC_ART,t,0x55,1);gc_end(&s,GC_ART,t+10,200,1,0);CHECK(!gc_due(&s,GC_ART,t+HOUR,1,0x55)&&gc_due(&s,GC_ART,t+20,1,0x77));
 /* a 404 elsewhere is an error */
 gc_begin(&s,GC_RADIO,t,0,1);CHECK(!gc_end(&s,GC_RADIO,t+10,404,1,0)&&s.resting);
 /* exponential backoff after any error: 30 s, 60 s, ... capped at 30 min; everything rests */
 gc_init(&s);t=100000;expect=30000;
 for(i=0;i<9;i++){gc_begin(&s,GC_WEATHER,t,0,1);CHECK(!gc_end(&s,GC_WEATHER,t,500,1,0));CHECK(s.backoff==expect);
  CHECK(!gc_due(&s,GC_TIME,t+expect-1,1,0)&&!gc_due(&s,GC_WEATHER,t+expect-1,1,0)&&!gc_due(&s,GC_LYRICS,t+expect-1,1,9)&&!gc_voice_allowed(&s,t+expect-1,1,1));
  CHECK(gc_rest_left(&s,t+1000)==expect-1000);
  CHECK(gc_due(&s,GC_WEATHER,t+expect,1,0));   /* a failed periodic job is retried once the rest ends */
  t+=expect;expect=expect*2>1800000u?1800000u:expect*2;}
 CHECK(s.backoff==1800000u);
 /* one success clears it */
 gc_begin(&s,GC_WEATHER,t,0,1);CHECK(gc_end(&s,GC_WEATHER,t,200,1,0)&&!s.resting&&!s.backoff);CHECK(!gc_due(&s,GC_WEATHER,t+1,1,0)&&gc_due(&s,GC_TIME,t+1,1,0));
 /* 429 retry_after longer than the backoff wins; capped at 24 h */
 gc_begin(&s,GC_VOICE,t,0,3);gc_end(&s,GC_VOICE,t,429,1,120);CHECK(s.backoff==30000u&&gc_rest_left(&s,t)==120000u);
 CHECK(!gc_due(&s,GC_TIME,t+119999,1,0)&&gc_due(&s,GC_TIME,t+120000,1,0));
 t+=120000;gc_begin(&s,GC_TIME,t,0,3);gc_end(&s,GC_TIME,t,429,1,999999);CHECK(gc_rest_left(&s,t)==86400000u);
 t+=86400000u;gc_begin(&s,GC_TIME,t,0,3);gc_end(&s,GC_TIME,t,200,1,0);
 /* shorter retry_after than the backoff: the backoff wins */
 gc_init(&s);gc_begin(&s,GC_TIME,t,0,3);gc_end(&s,GC_TIME,t,500,1,0);gc_begin(&s,GC_TIME,t+30000,0,3);gc_end(&s,GC_TIME,t+30000,429,1,5);CHECK(gc_rest_left(&s,t+30000)==60000u);
 /* never reached the gateway: still backs off, but the song is asked again later and voice is not counted */
 gc_init(&s);gc_begin(&s,GC_LYRICS,t,0x99,3);CHECK(!gc_end(&s,GC_LYRICS,t,0,0,0)&&s.resting&&s.song_lyrics==0);CHECK(!gc_due(&s,GC_LYRICS,t+29999,1,0x99)&&gc_due(&s,GC_LYRICS,t+30000,1,0x99));
 /* voice: >= 10 s apart and 40 per day on the car */
 gc_init(&s);t=1000;
 for(i=0;i<40;i++){CHECK(gc_voice_allowed(&s,t,1,20000));gc_begin(&s,GC_VOICE,t,0,20000);gc_end(&s,GC_VOICE,t+3000,200,1,0);CHECK(!gc_voice_allowed(&s,t+9999,1,20000));t+=10000;}
 CHECK(!gc_voice_allowed(&s,t,1,20000)&&s.voice_count==40);
 CHECK(gc_voice_allowed(&s,t,1,20001));gc_begin(&s,GC_VOICE,t,0,20001);CHECK(s.voice_count==1);
 gc_end(&s,GC_VOICE,t,0,0,0);CHECK(s.voice_count==0);   /* not reached: not counted */
 /* other car-side minimums stay under the server counters */
 CHECK(gc_min_ms[GC_RADIO]*20u>=HOUR&&gc_min_ms[GC_CHAT]*6u>=MIN&&gc_min_ms[GC_STATIONS]*240u>=HOUR&&gc_min_ms[GC_MUSIC]*30u>=HOUR&&gc_min_ms[GC_LOGS]*20u<=24u*HOUR);
 CHECK(gc_min_ms[GC_VOICE]*6u>=MIN&&gc_min_ms[GC_TIME]>=HOUR&&gc_min_ms[GC_WEATHER]>=15*MIN&&gc_min_ms[GC_UPDATE]>=6*HOUR);
 /* tick wrap-around */
 gc_init(&s);t=0xfffff000u;gc_begin(&s,GC_WEATHER,t,0,1);gc_end(&s,GC_WEATHER,t,200,1,0);CHECK(!gc_due(&s,GC_WEATHER,t+15*MIN-1,1,0)&&gc_due(&s,GC_WEATHER,t+15*MIN,1,0));
 gc_begin(&s,GC_TIME,t,0,1);gc_end(&s,GC_TIME,t,500,1,0);CHECK(!gc_ready(&s,t+29999,1)&&gc_ready(&s,t+30000,1));
 return 0;}
GC_U32 Count(void){return checks;}
