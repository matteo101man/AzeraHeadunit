/* When G Market may call the cloud (cloud/API.md "Limits", G Market row).
 *
 * Pure: the caller passes the tick and whether the ESP32 link is online, so
 * validate-cloud-sched.py runs this exact code as ARM.
 *  - Nothing runs unless online (gm_wifi_view.network.state==AS_ONLINE).
 *  - Minimum intervals: time >= 1 h, weather >= 15 min, update check >= 6 h,
 *    lyrics and art once per song. The other endpoints get car-side minimums
 *    well under the server's per-hour/per-day counters (table below).
 *  - Any error or 429 rests EVERY endpoint: 30 s, doubling up to 30 min, or
 *    the server's retry_after when that is longer (capped at 24 h). One success
 *    clears it. A failed periodic job is retried when the rest ends.
 *  - Voice: one request at a time (the UI disables the button), >= 10 s apart,
 *    and at most 40 per calendar day counted on the car too.
 *  - ChatGPT page: one question at a time, >= 10 s apart (the server caps 80/day). */
#ifndef GM_CLOUD_SCHED_C
#define GM_CLOUD_SCHED_C
typedef unsigned int GC_U32;
enum{GC_TIME,GC_WEATHER,GC_UPDATE,GC_LYRICS,GC_ART,GC_RADIO,GC_LOGS,GC_MUSIC,GC_CHAT,GC_FILE,GC_VOICE,GC_STATIONS,GC_JOBS};
#define GC_BACKOFF_MIN 30000u
#define GC_BACKOFF_MAX 1800000u
#define GC_RETRY_AFTER_MAX 86400u
#define GC_VOICE_PER_DAY 40u
/* Minimum time between two attempts of the same job (ms). Server limits in brackets. */
static const GC_U32 gc_min_ms[GC_JOBS]={
 3600000u,    /* time: >= 1 h                      [30/min] */
 900000u,     /* weather: >= 15 min                [10/h]   */
 21600000u,   /* update check: >= 6 h              [20/day] */
 0u,          /* lyrics: once per song             [60/h]   */
 0u,          /* art: once per song                [60/h]   */
 600000u,     /* radio list: 10 min                [20/h]   */
 300000u,     /* log upload: 5 min                 [20/day] */
 600000u,     /* music manifest: 10 min            [30/h]   */
 10000u,      /* ChatGPT question: 10 s            [6/min, 80/day] */
 5000u,       /* one file download (update, music, assistant): 5 s apart */
 10000u,      /* voice: 10 s                       [6/min, 40/day] */
 15000u};     /* globe: one country's stations: 15 s (cached per country on the car) [radio 240/h] */
typedef struct{
 GC_U32 last[GC_JOBS];unsigned char ran[GC_JOBS],retry[GC_JOBS];
 GC_U32 song_lyrics,song_art;       /* song keys already asked for (once per song) */
 GC_U32 backoff,resume_at;int resting;GC_U32 failures,successes;
 GC_U32 voice_day,voice_count;
} GC_SCHED;
static void gc_init(GC_SCHED*s){unsigned char*p=(unsigned char*)s;GC_U32 i;for(i=0;i<sizeof*s;i++)p[i]=0;}
/* Online and not resting after an error. */
static int gc_ready(const GC_SCHED*s,GC_U32 now,int online){return online&&(!s->resting||(int)(now-s->resume_at)>=0);}
/* ms until the rest ends (0 = not resting) */
static GC_U32 gc_rest_left(const GC_SCHED*s,GC_U32 now){return s->resting&&(int)(s->resume_at-now)>0?s->resume_at-now:0;}
/* song: key of the song wanting lyrics/art (0 = none). */
static int gc_due(const GC_SCHED*s,int job,GC_U32 now,int online,GC_U32 song){
 if(job<0||job>=GC_JOBS||!gc_ready(s,now,online))return 0;
 if(job==GC_LYRICS)return song&&song!=s->song_lyrics;
 if(job==GC_ART)return song&&song!=s->song_art;
 if(!s->ran[job])return 1;
 if(s->retry[job])return (GC_U32)(now-s->last[job])>=gc_min_ms[GC_FILE];   /* a retry still waits the rest (gc_ready) */
 return (GC_U32)(now-s->last[job])>=gc_min_ms[job];}
/* Voice may start (also checks the per-day count; day = local day number). */
static int gc_voice_allowed(const GC_SCHED*s,GC_U32 now,int online,GC_U32 day){
 if(!gc_due(s,GC_VOICE,now,online,0))return 0;return s->voice_day!=day||s->voice_count<GC_VOICE_PER_DAY;}
static void gc_begin(GC_SCHED*s,int job,GC_U32 now,GC_U32 song,GC_U32 day){
 if(job<0||job>=GC_JOBS)return;s->last[job]=now;s->ran[job]=1;s->retry[job]=0;
 if(job==GC_LYRICS)s->song_lyrics=song;if(job==GC_ART)s->song_art=song;
 if(job==GC_VOICE){if(s->voice_day!=day){s->voice_day=day;s->voice_count=0;}s->voice_count++;}}
/* After the request: status = HTTP status (0 if none arrived), reached = the
 * gateway answered at all, retry_after = server's seconds (0 = none). A 404 is
 * a normal answer for lyrics and art ("none found"). Returns 1 on success. */
static int gc_end(GC_SCHED*s,int job,GC_U32 now,int status,int reached,GC_U32 retry_after){
 int ok=reached&&((status>=200&&status<300)||(status==404&&(job==GC_LYRICS||job==GC_ART)));
 if(ok){s->backoff=0;s->resting=0;s->successes++;return 1;}
 s->failures++;
 s->backoff=s->backoff?(s->backoff>=GC_BACKOFF_MAX/2?GC_BACKOFF_MAX:s->backoff*2):GC_BACKOFF_MIN;
 {GC_U32 wait=s->backoff;if(retry_after){GC_U32 ra=(retry_after>GC_RETRY_AFTER_MAX?GC_RETRY_AFTER_MAX:retry_after)*1000u;if(ra>wait)wait=ra;}
  s->resting=1;s->resume_at=now+wait;}
 if(job>=0&&job<GC_JOBS){
  /* Periodic jobs try again after the rest; per-song jobs too when the request never reached the gateway. */
  if(job==GC_TIME||job==GC_WEATHER||job==GC_UPDATE||job==GC_LOGS)s->retry[job]=1;
  if(!reached&&job==GC_LYRICS)s->song_lyrics=0;
  if(!reached&&job==GC_ART)s->song_art=0;
  if(!reached&&job==GC_VOICE&&s->voice_count)s->voice_count--;}
 return 0;}
#endif
