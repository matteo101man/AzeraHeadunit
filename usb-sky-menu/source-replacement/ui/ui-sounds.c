/* G Market UI sounds: small demoscene / Dreamcast-style effects, synthesized
 * on demand (no sample assets) and played through the car's prompt-audio
 * route: wave device 1 (22 kHz mono, the factory TTS path), inside the D0 FD
 * 02/03 route lease the runtime negotiates with the car (gm_runtime_tone).
 *
 * Sounds requested during one UI message are merged (highest priority wins),
 * then started from the 20 ms UI timer, so a tap that also opens a page plays
 * one sound. Nothing here blocks: the lease and the wave header are polled. */
enum {GM_SFX_NONE,GM_SFX_TICK,GM_SFX_SELECT,GM_SFX_BACK,GM_SFX_OPEN,GM_SFX_WARN,GM_SFX_DONE,
      GM_SFX_DISCONNECT,GM_SFX_CONNECT,GM_SFX_ERROR,GM_SFX_BOOT,GM_SFX_PARK_WARN,GM_SFX_PARK_CLOSE,GM_SFX_VOICE,GM_SFX_COUNT};   /* VOICE: K.K.'s spoken answer (ui/cloud-voice.c), never cut by a click */
#define GM_SFX_HAS_PARK_BEEP 1
#define GM_SFX_RATE 22000
#define GM_SFX_MAX (GM_SFX_RATE*2)
typedef U32 (*GM_SFX_OPENFN)(H*,U32,const void*,U32,U32,U32);
typedef U32 (*GM_SFX_HDRFN)(H,void*,U32);
typedef U32 (*GM_SFX_HFN)(H);
typedef U32 (*GM_SFX_COUNTFN)(void);
typedef struct{unsigned short tag,channels;U32 rate,bytes;unsigned short align,bits,extra;} GM_SFX_FMT;
typedef struct{void*data;U32 length,recorded,user;volatile U32 flags;U32 loops;void*next;U32 reserved;} GM_SFX_HDR;
static GM_SFX_OPENFN gm_sfx_open;static GM_SFX_HDRFN gm_sfx_prepare,gm_sfx_unprepare,gm_sfx_write;static GM_SFX_HFN gm_sfx_reset,gm_sfx_closewave;
static GM_SFX_COUNTFN gm_sfx_count;
static const GM_SFX_FMT gm_sfx_format={1,1,GM_SFX_RATE,GM_SFX_RATE*2,2,16,0};
static GM_SFX_HDR gm_sfx_header;static H gm_sfx_wave;static U32 gm_sfx_device,gm_sfx_ready,gm_sfx_tried;
static short gm_sfx_pcm[GM_SFX_MAX];static U32 gm_sfx_frames;
static U32 gm_sfx_pending,gm_sfx_waiting,gm_sfx_wait_since,gm_sfx_playing,gm_sfx_ends,gm_sfx_leased,gm_sfx_enabled=1;
static U32 gm_sfx_played,gm_sfx_dropped;
/* GM_SFX_VOICE plays an outside buffer (the cloud voice answer, 16-bit mono)
 * at its own rate on the same device and route lease as the clicks. */
static const short*gm_sfx_ext_pcm;static U32 gm_sfx_ext_frames,gm_sfx_ext_rate,gm_sfx_voice_at;static GM_SFX_FMT gm_sfx_ext_format;
/* Set while the iPhone mirror is open: keep the prompt route leased for its audio. */
static U32 gm_sfx_hold;

/* ---- synthesis (integer only) ---- */
static short gm_sfx_sine[1024];
static void gm_sfx_tables(void){int i;long long x=0,y=32767LL<<16; /* "magic circle" oscillator, 1024 steps per turn */
 const long long k=402;               /* 2*pi/1024 in 1/65536 units */
 for(i=0;i<1024;i++){gm_sfx_sine[(i+256)&1023]=(short)(y>>16);x+=(y*k)>>16;y-=(x*k)>>16;}
 /* the recurrence starts at the cosine peak: rotate so index 0 = sin(0) */
}
/* FM voice: carrier freq f (Hz), modulator ratio num/den, modulation index
 * that decays with the envelope (bright attack, glassy tail). */
typedef struct{U32 at,len,freq;int ratio_num,ratio_den,index,wave,level;} GM_SFX_NOTE;
enum {GM_SFX_FM=0,GM_SFX_PULSE=1,GM_SFX_SWEEP=2};
static void gm_sfx_render(const GM_SFX_NOTE*notes,U32 count,U32 total_ms,int echo_ms,int feedback){
 static int mix[GM_SFX_MAX];U32 total=total_ms*GM_SFX_RATE/1000,i,n;
 if(total>GM_SFX_MAX)total=GM_SFX_MAX;for(i=0;i<total;i++)mix[i]=0;
 for(n=0;n<count;n++){const GM_SFX_NOTE*v=&notes[n];U32 start=v->at*GM_SFX_RATE/1000,len=v->len*GM_SFX_RATE/1000,pc=0,pm=0,attack=GM_SFX_RATE/400;
  U32 dc=(U32)(((unsigned long long)v->freq<<32)/GM_SFX_RATE),dm=(U32)(((unsigned long long)v->freq*v->ratio_num/v->ratio_den<<32)/GM_SFX_RATE);
  int env=65536,decay=65536-(int)(5*65536/(len?len:1));        /* ~ -43 dB over the note */
  for(i=0;i<len&&start+i<total;i++){int s,amp,idx;
   amp=i<attack?(int)(i*65536/attack):env;env=(int)(((long long)env*decay)>>16);if(env<0)env=0;
   if(v->wave==GM_SFX_PULSE){U32 width=0x40000000u+(U32)((i*0x30000000ull)/(len?len:1)); /* PWM sweep */s=pc<width?12000:-12000;
    s=(s+gm_sfx_sine[(pc>>22)&1023]/3);}
   else if(v->wave==GM_SFX_SWEEP){s=gm_sfx_sine[(pc>>22)&1023];dc+=dc>>11;}  /* rising "swish" */
   else{idx=(int)(((long long)v->index*amp)>>16);
    s=gm_sfx_sine[((pc>>22)+(U32)((gm_sfx_sine[(pm>>22)&1023]*idx)>>15))&1023];}
   mix[start+i]+=(int)(((long long)s*amp>>16)*v->level>>8);
   pc+=dc;pm+=dm;}}
 /* echo / feedback delay, the Dreamcast-menu "air" */
 if(echo_ms>0){U32 d=(U32)echo_ms*GM_SFX_RATE/1000;for(i=d;i<total;i++)mix[i]+=(int)(((long long)mix[i-d]*feedback)>>8);}
 for(i=0;i<total;i++){int s=mix[i]/2;if(s>24000)s=24000+(s-24000)/4;if(s<-24000)s=-24000+(s+24000)/4;if(s>32767)s=32767;if(s<-32767)s=-32767;gm_sfx_pcm[i]=(short)s;}
 /* short fade-out so a cut tail never clicks */
 for(i=0;i<220&&i<total;i++)gm_sfx_pcm[total-1-i]=(short)(gm_sfx_pcm[total-1-i]*(int)i/220);
 gm_sfx_frames=total;
}
#define GM_N(at,len,f,rn,rd,ix,w,lv) {at,len,f,rn,rd,ix,w,lv}
static void gm_sfx_make(U32 id){
 switch(id){
 case GM_SFX_TICK:{static const GM_SFX_NOTE n[]={GM_N(0,45,1568,7,2,700,GM_SFX_FM,150)};gm_sfx_render(n,1,110,38,70);break;}
 case GM_SFX_SELECT:{static const GM_SFX_NOTE n[]={GM_N(0,40,1319,3,1,500,GM_SFX_FM,140),GM_N(32,60,1976,3,1,500,GM_SFX_FM,140)};gm_sfx_render(n,2,190,55,80);break;}
 case GM_SFX_OPEN:{static const GM_SFX_NOTE n[]={GM_N(0,45,523,2,1,300,GM_SFX_PULSE,90),GM_N(30,45,659,2,1,300,GM_SFX_PULSE,90),GM_N(60,45,784,2,1,300,GM_SFX_PULSE,90),
  GM_N(90,120,1047,7,2,800,GM_SFX_FM,150)};gm_sfx_render(n,4,330,70,90);break;}
 case GM_SFX_BACK:{static const GM_SFX_NOTE n[]={GM_N(0,50,1175,3,1,500,GM_SFX_FM,130),GM_N(40,90,784,3,1,500,GM_SFX_FM,130)};gm_sfx_render(n,2,240,60,80);break;}
 case GM_SFX_WARN:{static const GM_SFX_NOTE n[]={GM_N(0,70,880,1,1,900,GM_SFX_FM,150),GM_N(120,70,880,1,1,900,GM_SFX_FM,150)};gm_sfx_render(n,2,300,0,0);break;}
 case GM_SFX_DONE:{static const GM_SFX_NOTE n[]={GM_N(0,70,784,7,2,700,GM_SFX_FM,140),GM_N(60,70,1047,7,2,700,GM_SFX_FM,140),GM_N(120,240,1319,7,2,900,GM_SFX_FM,160)};gm_sfx_render(n,3,520,90,100);break;}
 case GM_SFX_CONNECT:{static const GM_SFX_NOTE n[]={GM_N(0,140,262,1,1,0,GM_SFX_SWEEP,70),
  GM_N(40,60,523,7,2,700,GM_SFX_FM,120),GM_N(85,60,659,7,2,700,GM_SFX_FM,120),GM_N(130,60,784,7,2,700,GM_SFX_FM,120),GM_N(175,60,988,7,2,700,GM_SFX_FM,120),
  GM_N(220,380,1175,7,2,1000,GM_SFX_FM,160)};gm_sfx_render(n,6,820,110,110);break;}
 case GM_SFX_DISCONNECT:{static const GM_SFX_NOTE n[]={GM_N(0,60,1175,3,1,500,GM_SFX_FM,120),GM_N(55,60,988,3,1,500,GM_SFX_FM,120),GM_N(110,60,784,3,1,500,GM_SFX_FM,120),
  GM_N(165,300,523,3,1,600,GM_SFX_FM,140)};gm_sfx_render(n,4,640,100,90);break;}
 case GM_SFX_ERROR:{static const GM_SFX_NOTE n[]={GM_N(0,110,196,1,1,0,GM_SFX_PULSE,120),GM_N(0,110,208,1,1,0,GM_SFX_PULSE,90),
  GM_N(150,160,147,1,1,0,GM_SFX_PULSE,120),GM_N(150,160,156,1,1,0,GM_SFX_PULSE,90)};gm_sfx_render(n,4,380,0,0);break;}
 case GM_SFX_BOOT:{static const GM_SFX_NOTE n[]={GM_N(0,500,131,1,1,0,GM_SFX_SWEEP,60),
  GM_N(60,70,392,7,2,800,GM_SFX_FM,110),GM_N(130,70,523,7,2,800,GM_SFX_FM,110),GM_N(200,70,659,7,2,800,GM_SFX_FM,110),GM_N(270,70,784,7,2,800,GM_SFX_FM,110),
  GM_N(340,70,1047,7,2,800,GM_SFX_FM,120),GM_N(410,600,1568,7,2,1200,GM_SFX_FM,150),GM_N(410,600,784,2,1,300,GM_SFX_PULSE,60)};gm_sfx_render(n,8,1500,140,120);break;}
 /* Automotive parking-sensor sonar beeps (clean 1.4 kHz caution chirp & urgent 2.2 kHz close double-chirp) */
 case GM_SFX_PARK_WARN:{static const GM_SFX_NOTE n[]={GM_N(0,68,1420,2,1,180,GM_SFX_FM,165)};gm_sfx_render(n,1,90,0,0);break;}
 case GM_SFX_PARK_CLOSE:{static const GM_SFX_NOTE n[]={GM_N(0,52,2240,2,1,160,GM_SFX_FM,185),GM_N(92,52,2240,2,1,160,GM_SFX_FM,185)};gm_sfx_render(n,2,165,0,0);break;}
 default:gm_sfx_frames=0;
 }
}

/* ---- playback ---- */
static void gm_sfx_init(void){H core;
 if(gm_sfx_tried)return;gm_sfx_tried=1;gm_sfx_tables();
 core=GetModuleHandleW(L("coredll.dll"));
 gm_sfx_count=(GM_SFX_COUNTFN)oemexport(core,L("waveOutGetNumDevs"));gm_sfx_open=(GM_SFX_OPENFN)oemexport(core,L("waveOutOpen"));
 gm_sfx_prepare=(GM_SFX_HDRFN)oemexport(core,L("waveOutPrepareHeader"));gm_sfx_unprepare=(GM_SFX_HDRFN)oemexport(core,L("waveOutUnprepareHeader"));
 gm_sfx_write=(GM_SFX_HDRFN)oemexport(core,L("waveOutWrite"));gm_sfx_reset=(GM_SFX_HFN)oemexport(core,L("waveOutReset"));gm_sfx_closewave=(GM_SFX_HFN)oemexport(core,L("waveOutClose"));
 gm_sfx_ready=gm_sfx_count&&gm_sfx_open&&gm_sfx_prepare&&gm_sfx_unprepare&&gm_sfx_write&&gm_sfx_reset&&gm_sfx_closewave&&gm_sfx_count()>0;
 /* Device 1 is the factory prompt (TTS) output; device 0 is the music decoder's. */
 gm_sfx_device=gm_sfx_ready&&gm_sfx_count()>1?1:0;
 logline(gm_sfx_ready?L("UI sounds ready (prompt-audio wave device)."):L("UI sounds unavailable: no wave output."));
}
static void gm_heartbeat_step_set(U32 step);   /* ui/boot-health.c: names the step if the wave driver blocks */
static void gm_sfx_stop_wave(void){
 if(!gm_sfx_wave)return;gm_heartbeat_step_set(61);gm_sfx_reset(gm_sfx_wave);gm_sfx_unprepare(gm_sfx_wave,&gm_sfx_header,sizeof gm_sfx_header);
 if(!gm_sfx_closewave(gm_sfx_wave))gm_sfx_wave=0;else gm_sfx_ready=0;gm_sfx_header.flags=0;gm_sfx_playing=0;gm_heartbeat_step_set(23);}
static W *controller_copy(W *out,const W *in);static W *controller_number(W *out,int v);static void gm_sfx_note(const W*what,U32 v);
static void gm_sfx_start(U32 id,U32 now){U32 r,rate=GM_SFX_RATE;const GM_SFX_FMT*fmt=&gm_sfx_format;
 gm_sfx_stop_wave();
 if(id==GM_SFX_VOICE){if(!gm_sfx_ext_pcm||!gm_sfx_ext_frames||!gm_sfx_ready)return;rate=gm_sfx_ext_rate;
  gm_sfx_ext_format.tag=1;gm_sfx_ext_format.channels=1;gm_sfx_ext_format.rate=rate;gm_sfx_ext_format.bytes=rate*2;gm_sfx_ext_format.align=2;gm_sfx_ext_format.bits=16;gm_sfx_ext_format.extra=0;fmt=&gm_sfx_ext_format;
  gm_sfx_header.data=(void*)gm_sfx_ext_pcm;gm_sfx_header.length=gm_sfx_ext_frames*2;gm_sfx_frames=gm_sfx_ext_frames;}
 else{gm_sfx_make(id);if(!gm_sfx_frames||!gm_sfx_ready)return;gm_sfx_header.data=gm_sfx_pcm;gm_sfx_header.length=gm_sfx_frames*2;}gm_sfx_header.recorded=gm_sfx_header.user=gm_sfx_header.flags=gm_sfx_header.loops=gm_sfx_header.reserved=0;gm_sfx_header.next=0;
 gm_heartbeat_step_set(60);r=gm_sfx_open(&gm_sfx_wave,gm_sfx_device,fmt,0,0,0);gm_heartbeat_step_set(62);
 if(!r)r=gm_sfx_prepare(gm_sfx_wave,&gm_sfx_header,sizeof gm_sfx_header);
 if(!r)r=gm_sfx_write(gm_sfx_wave,&gm_sfx_header,sizeof gm_sfx_header);gm_heartbeat_step_set(23);
 if(r){if(gm_sfx_wave){gm_sfx_closewave(gm_sfx_wave);gm_sfx_wave=0;}gm_sfx_dropped++;gm_sfx_note(L("UI sound: wave output error"),r);return;}
 gm_sfx_playing=id;gm_sfx_ends=now+(U32)((unsigned long long)gm_sfx_frames*1000/rate)+80;gm_sfx_played++;if(id==GM_SFX_VOICE)gm_sfx_voice_at=now|1u;}
/* The cloud voice answer: pcm stays the caller's until gm_sfx_voice_playing() is 0. */
static void gm_sfx_play_pcm(const short*pcm,U32 frames,U32 rate){gm_sfx_ext_pcm=pcm;gm_sfx_ext_frames=frames;gm_sfx_ext_rate=rate;gm_sfx_voice_at=0;gm_sfx_pending=GM_SFX_VOICE;}
static int gm_sfx_voice_playing(void){return gm_sfx_pending==GM_SFX_VOICE||gm_sfx_playing==GM_SFX_VOICE;}
/* Newest n frames of the answer being heard now (for K.K.'s mouth); 0 when none plays. */
static int gm_sfx_voice_frame(U32 now,short*out,U32 n){U32 pos,i;
 if(gm_sfx_playing!=GM_SFX_VOICE||!gm_sfx_voice_at||!gm_sfx_ext_pcm)return 0;
 pos=(U32)((unsigned long long)(now-gm_sfx_voice_at)*gm_sfx_ext_rate/1000);if(pos>=gm_sfx_ext_frames)return 0;
 for(i=0;i<n;i++)out[i]=pos+i<gm_sfx_ext_frames?gm_sfx_ext_pcm[pos+i]:0;return 1;}
/* Request a sound (any thread that owns the UI). Higher id = higher priority. */
static void gm_ui_sound(U32 id){if(!gm_sfx_enabled||id<=GM_SFX_NONE||id>=GM_SFX_COUNT)return;if(id>gm_sfx_pending)gm_sfx_pending=id;}
/* Runtime log, each different message once per 30 s (taps must not flood it). */
static void gm_sfx_note(const W*what,U32 v){static const W*last;static U32 at;W t[120],*o;U32 now=GetTickCount();
 if(what==last&&(U32)(now-at)<30000u)return;last=what;at=now;o=controller_copy(t,what);o=controller_copy(o,L(" ("));o=controller_number(o,(int)v);
 o=controller_copy(o,L("), played "));o=controller_number(o,(int)gm_sfx_played);o=controller_copy(o,L(" dropped "));o=controller_number(o,(int)gm_sfx_dropped);controller_copy(o,L(")"));logline(t);}
/* 20 ms UI timer: lease the prompt route when the car link is up, then play. */
static void gm_sfx_poll(U32 now){U32 phase;
 if(!gm_sfx_tried)gm_sfx_init();
 if(gm_sfx_playing&&((gm_sfx_header.flags&1)||(int)(now-gm_sfx_ends)>=0))gm_sfx_stop_wave();
 phase=gm_runtime_tone_phase();
 if(gm_sfx_playing==GM_SFX_VOICE&&gm_sfx_pending&&gm_sfx_pending!=GM_SFX_VOICE)gm_sfx_pending=0;   /* a click never cuts K.K.'s answer */
 if(gm_sfx_pending){
  if(phase==GM_SPEECH_DETACHED||phase==0xffffffffu){         /* no car link: play directly (bench / emulator) */
   gm_sfx_start(gm_sfx_pending,now);gm_sfx_pending=0;}
  else if(phase==GM_SPEECH_GRANTED){if(gm_media_mode&&gm_sfx_waiting&&(U32)(now-gm_sfx_wait_since)<250u)return;   /* Media mode: 'granted' = request submitted; let the car switch the route */
   gm_sfx_leased=1;gm_sfx_start(gm_sfx_pending,now);gm_sfx_pending=0;gm_sfx_waiting=0;}
  else if(!gm_sfx_waiting){GM_U32 t=gm_runtime_tone(0);if(t==GM_ACCEPTED){gm_sfx_waiting=1;gm_sfx_wait_since=now;}
   else if(gm_media_mode){gm_sfx_note(L("UI sound: route request refused, playing directly"),t);gm_sfx_start(gm_sfx_pending,now);gm_sfx_pending=0;}
   else{gm_sfx_note(L("UI sound dropped: route request refused"),t);gm_sfx_dropped++;gm_sfx_pending=0;}}
  /* Media mode (UComH seat): the car's grant reply goes to the factory voice
   * handler, not to G Market, so it never arrives here (1.3.0-1.5.0: every
   * click silent). Play after 300 ms anyway; the lease then times out to
   * UNKNOWN and is released below, handing the route back. */
  else if(gm_media_mode&&((U32)(now-gm_sfx_wait_since)>300||phase==GM_SPEECH_UNKNOWN)){gm_sfx_note(L("UI sound: no grant from the car, playing directly"),phase);gm_sfx_start(gm_sfx_pending,now);gm_sfx_pending=0;gm_sfx_waiting=0;}
  else if((U32)(now-gm_sfx_wait_since)>1500||phase==GM_SPEECH_UNKNOWN){gm_sfx_note(L("UI sound dropped: no grant from the car"),phase);gm_sfx_dropped++;gm_sfx_pending=0;gm_sfx_waiting=0;}
 }
 if(gm_sfx_hold&&!gm_sfx_pending&&!gm_sfx_waiting&&(phase==GM_SPEECH_IDLE||phase==GM_SPEECH_RELEASED)&&gm_runtime_tone(0)==GM_ACCEPTED){gm_sfx_waiting=1;gm_sfx_wait_since=now;}
 if(gm_sfx_waiting&&!gm_sfx_pending&&(phase==GM_SPEECH_GRANTED||(U32)(now-gm_sfx_wait_since)>1500))gm_sfx_waiting=0;
 /* Hand the route back 400 ms after the last sound so the car's own audio resumes. */
 if(!gm_sfx_hold&&!gm_sfx_pending&&!gm_sfx_playing&&phase==GM_SPEECH_GRANTED&&(int)(now-gm_sfx_ends)>=(gm_media_mode?1200:400)){gm_runtime_tone(1);gm_sfx_leased=0;}
 if(phase==GM_SPEECH_UNKNOWN&&!gm_sfx_pending&&!gm_sfx_playing)gm_runtime_tone(1);
}
static void gm_sfx_close(void){gm_sfx_pending=0;gm_sfx_stop_wave();gm_sfx_ext_pcm=0;gm_sfx_ext_frames=0;}
