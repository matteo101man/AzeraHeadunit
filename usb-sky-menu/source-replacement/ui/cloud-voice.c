/* Voice assistant: hold K.K. (tap area 435..588 x 228..370) and speak.
 *
 *  - A short tap keeps its old meaning (scene.c: the factory voice command).
 *    Holding for GM_CV_HOLD_MS starts the recording instead.
 *  - Capture: the head unit's microphone (the one wave input device, the same
 *    path ui/kk-listen.c uses), 16 kHz mono 16-bit, up to 8 s. K.K.'s own
 *    music listening lets go of the microphone first and waits 30 s.
 *  - Letting go (or 8 s) sends it: POST /voice?rate=16000 on the cloud worker
 *    (ui/cloud.c). The answer is "text=<answer>\n" then 16-bit mono PCM at
 *    22050 Hz, played on the UI-sound device (ui/ui-sounds.c GM_SFX_VOICE);
 *    K.K.'s mouth follows those samples (kk-listen.c gm_sfx_voice_frame).
 *  - While a request runs (recording, sending, speaking) the K.K. button is
 *    disabled: taps there are swallowed.
 * Everything here runs on the UI timer and never waits: waveIn calls return
 * at once, the network is on the worker. The environment functions
 * (gm_cv_env_*) come from ui/cloud.c, or from validate-cloud-voice.py. */
#ifndef GM_CLOUD_VOICE_C
#define GM_CLOUD_VOICE_C
#include "../runtime/net-http.c"   /* gn_utf8_to_w */
enum{GM_CV_IDLE,GM_CV_PRESSED,GM_CV_RECORDING,GM_CV_SENDING,GM_CV_SPEAKING,GM_CV_REFUSED};
#define GM_CV_HOLD_MS 700u
#define GM_CV_RATE 16000u
#define GM_CV_MAX_MS 8000u
#define GM_CV_MAX (GM_CV_RATE*8u)       /* 8 s = 256000 bytes, the API limit */
#define GM_CV_MIN (GM_CV_RATE/2u)       /* under 0.5 s is not worth a request */
#define GM_CV_ANSWER_RATE 22050u
#define GM_CV_WAIT_MS 110000u           /* the worker gives up at 95 s */
#define GM_CV_BLOCKS 6
#define GM_CV_BLOCK 1024
typedef struct{char*data;U32 size,recorded,user;volatile U32 flags;U32 loops;void*next;U32 reserved;} GM_CV_WHDR;   /* WAVEHDR */
typedef struct{unsigned short tag,channels;U32 rate,bytes;unsigned short align,bits,extra;} GM_CV_WFMT;
static U32(*gm_cv_in_open)(H*,U32,const GM_CV_WFMT*,U32,U32,U32);static U32(*gm_cv_in_hdr)(H,GM_CV_WHDR*,U32);static U32(*gm_cv_in_unhdr)(H,GM_CV_WHDR*,U32);
static U32(*gm_cv_in_add)(H,GM_CV_WHDR*,U32);static U32(*gm_cv_in_start)(H);static U32(*gm_cv_in_reset)(H);static U32(*gm_cv_in_close)(H);
/* environment (ui/cloud.c) */
static int gm_cv_env_ready(const W**why);                /* online, car key, not resting, voice allowed today */
static int gm_cv_env_mic_free(void);                     /* no call, no factory voice command */
static void gm_cv_env_kk_pause(U32 now);                 /* K.K.'s music listening lets go of the microphone */
static int gm_cv_env_bind(void);                         /* fills gm_cv_in_* */
static short*gm_cv_env_buffer(void);                     /* GM_CV_MAX samples for the recording, 0 = none */
static int gm_cv_env_send(const short*pcm,U32 samples);  /* hands the recording to the worker */
static int gm_cv_env_reply(const short**pcm,U32*frames,const W**text);   /* 0 waiting, 1 answer, -1 failed (text = why) */
static void gm_cv_env_release(void);                     /* the answer buffer is free again */
static void gm_cv_env_note(const W*text);                /* toast + log */
static void gm_sfx_play_pcm(const short*pcm,U32 frames,U32 rate);static int gm_sfx_voice_playing(void);

static short*gm_cv_pcm;static U32 gm_cv_samples;   /* the recording (owned by ui/cloud.c) */
static int gm_cv_state,gm_cv_x,gm_cv_y,gm_cv_swallow,gm_cv_touch;   /* touch: the current touch started on K.K. */static U32 gm_cv_at;static H gm_cv_wave;
static GM_CV_WHDR gm_cv_hdr[GM_CV_BLOCKS];static short gm_cv_blk[GM_CV_BLOCKS][GM_CV_BLOCK];
static U32 gm_cv_requests,gm_cv_answers,gm_cv_refusals;

/* ui/chat.c (ChatGPT page, tap to talk) records through the same capture while
 * gm_cv_state stays IDLE; this keeps its buffers flowing. 0 in the hold-K.K. path. */
static int gm_cv_chat_mode;
static int gm_cv_busy(void){return gm_cv_state==GM_CV_RECORDING||gm_cv_state==GM_CV_SENDING||gm_cv_state==GM_CV_SPEAKING;}
static int gm_cv_mic_busy(void){return gm_cv_state==GM_CV_RECORDING||gm_cv_wave!=0;}
static int gm_cv_in_area(int x,int y){return x>=435&&x<588&&y>=228&&y<370;}

/* ---- microphone ---- */
static void gm_cv_collect(void){int i;
 if(!gm_cv_pcm)return;
 for(i=0;i<GM_CV_BLOCKS;i++){GM_CV_WHDR*h=&gm_cv_hdr[i];U32 n,k;if(!(h->flags&1))continue;   /* WHDR_DONE */
  n=h->recorded/2;if(n>GM_CV_BLOCK)n=GM_CV_BLOCK;
  for(k=0;k<n&&gm_cv_samples<GM_CV_MAX;k++)gm_cv_pcm[gm_cv_samples++]=gm_cv_blk[i][k];
  h->recorded=0;h->flags&=~1u;
  if((gm_cv_state==GM_CV_RECORDING||gm_cv_chat_mode)&&gm_cv_wave&&gm_cv_samples<GM_CV_MAX)gm_cv_in_add(gm_cv_wave,h,sizeof*h);}}
static void gm_cv_close_wave(void){int i;
 if(!gm_cv_wave)return;gm_cv_in_reset(gm_cv_wave);   /* marks queued blocks done; keeps what they hold */
 {int s=gm_cv_state,c=gm_cv_chat_mode;gm_cv_state=GM_CV_IDLE;gm_cv_chat_mode=0;gm_cv_collect();gm_cv_state=s;gm_cv_chat_mode=c;}
 for(i=0;i<GM_CV_BLOCKS;i++)if(gm_cv_hdr[i].flags&2)gm_cv_in_unhdr(gm_cv_wave,&gm_cv_hdr[i],sizeof gm_cv_hdr[i]);
 gm_cv_in_close(gm_cv_wave);gm_cv_wave=0;}
static int gm_cv_open(void){static const GM_CV_WFMT f={1,1,GM_CV_RATE,GM_CV_RATE*2,2,16,0};int i;
 if(!gm_cv_env_bind()||!gm_cv_in_open||!gm_cv_in_hdr||!gm_cv_in_unhdr||!gm_cv_in_add||!gm_cv_in_start||!gm_cv_in_reset||!gm_cv_in_close)return 0;
 gm_cv_wave=0;if(gm_cv_in_open(&gm_cv_wave,0xffffffffu,&f,0,0,0)||!gm_cv_wave){gm_cv_wave=0;return 0;}
 for(i=0;i<GM_CV_BLOCKS;i++){GM_CV_WHDR*h=&gm_cv_hdr[i];h->data=(char*)gm_cv_blk[i];h->size=sizeof gm_cv_blk[i];h->recorded=h->user=h->flags=h->loops=h->reserved=0;h->next=0;
  if(gm_cv_in_hdr(gm_cv_wave,h,sizeof*h)||gm_cv_in_add(gm_cv_wave,h,sizeof*h)){gm_cv_close_wave();return 0;}}
 if(gm_cv_in_start(gm_cv_wave)){gm_cv_close_wave();return 0;}
 return 1;}

/* ---- touch (scene.c) ---- */
/* Pen down inside K.K.'s tap area on the home page. */
static int gm_wifi_available(void);   /* ui/wifi.c: ESP32 bridge plugged in and answering */
static void gm_cv_press(int x,int y,U32 now){
 if(!gm_wifi_available()&&gm_cv_state==GM_CV_IDLE){gm_cv_touch=0;return;}   /* no bridge: holding K.K. is just the old tap */
 gm_cv_touch=1;if(gm_cv_state!=GM_CV_IDLE){gm_cv_swallow=1;return;}
 gm_cv_swallow=0;gm_cv_state=GM_CV_PRESSED;gm_cv_at=now;gm_cv_x=x;gm_cv_y=y;}
static void gm_cv_move(int x,int y){int dx=x-gm_cv_x,dy=y-gm_cv_y;
 if(gm_cv_state==GM_CV_PRESSED&&(dx<-12||dx>12||dy<-12||dy>12))gm_cv_state=GM_CV_IDLE;}
static void gm_cv_finish(U32 now);
/* Pen up. 1 = this touch belonged to the voice assistant (the tap does nothing else). */
static int gm_cv_release(U32 now){
 if(!gm_cv_touch)return 0;gm_cv_touch=0;   /* a touch elsewhere on the screen */
 if(gm_cv_swallow){gm_cv_swallow=0;if(gm_cv_busy())gm_cv_env_note(L("K.K. is still answering. One question at a time."));return 1;}
 if(gm_cv_state==GM_CV_PRESSED){gm_cv_state=GM_CV_IDLE;return 0;}   /* a short tap: the old K.K. tap */
 if(gm_cv_state==GM_CV_RECORDING){gm_cv_finish(now);return 1;}
 if(gm_cv_state==GM_CV_REFUSED){gm_cv_state=GM_CV_IDLE;return 1;}
 return gm_cv_busy();   /* the 8 s limit sent it while the finger was still down */}
static void gm_cv_finish(U32 now){
 gm_cv_close_wave();
 if(gm_cv_samples<GM_CV_MIN){gm_cv_state=GM_CV_IDLE;gm_cv_env_note(L("Keep holding K.K. while you speak, then let go."));return;}
 if(!gm_cv_env_send(gm_cv_pcm,gm_cv_samples)){gm_cv_state=GM_CV_IDLE;gm_cv_env_note(L("K.K. can't send that right now."));return;}
 gm_cv_requests++;gm_cv_state=GM_CV_SENDING;gm_cv_at=now;gm_cv_env_note(L("K.K. is thinking..."));}
/* UI timer (20 ms). */
static void gm_cv_poll(U32 now){
 if(gm_cv_state==GM_CV_PRESSED&&(U32)(now-gm_cv_at)>=GM_CV_HOLD_MS){const W*why=0;
  if(!gm_cv_env_ready(&why)){gm_cv_state=GM_CV_REFUSED;gm_cv_refusals++;gm_cv_env_note(why?why:L("K.K. can't reach the internet right now."));return;}
  if(!gm_cv_env_mic_free()){gm_cv_state=GM_CV_REFUSED;gm_cv_refusals++;gm_cv_env_note(L("The microphone is busy (call or voice command)."));return;}
  gm_cv_pcm=gm_cv_env_buffer();if(!gm_cv_pcm){gm_cv_state=GM_CV_REFUSED;gm_cv_refusals++;gm_cv_env_note(L("K.K. can't listen right now."));return;}
  gm_cv_env_kk_pause(now);gm_cv_samples=0;
  if(!gm_cv_open()){gm_cv_state=GM_CV_REFUSED;gm_cv_refusals++;gm_cv_env_note(L("The microphone could not be opened."));return;}
  gm_cv_state=GM_CV_RECORDING;gm_cv_at=now;gm_cv_env_note(L("Listening... let go of K.K. to send."));return;}
 if(gm_cv_state==GM_CV_RECORDING){gm_cv_collect();if(gm_cv_samples>=GM_CV_MAX||(U32)(now-gm_cv_at)>=GM_CV_MAX_MS)gm_cv_finish(now);return;}
 if(gm_cv_state==GM_CV_SENDING){const short*pcm=0;U32 frames=0;const W*text=0;int r=gm_cv_env_reply(&pcm,&frames,&text);
  if(!r){if((U32)(now-gm_cv_at)>GM_CV_WAIT_MS){gm_cv_env_release();gm_cv_state=GM_CV_IDLE;gm_cv_env_note(L("K.K. got no answer in time."));}return;}
  if(r<0||!text||!text[0]){gm_cv_env_release();gm_cv_state=GM_CV_IDLE;gm_cv_env_note(text?text:L("K.K. couldn't get an answer."));return;}
  /* the answer is shown as a large toast (no speech) */
  gm_cv_answers++;gm_toast_show(GM_TOAST_ANSWER,text,0);logline(text);gm_cv_env_release();gm_cv_state=GM_CV_IDLE;(void)pcm;(void)frames;return;}
 if(gm_cv_state==GM_CV_SPEAKING&&(U32)(now-gm_cv_at)>=300u&&(!gm_sfx_voice_playing()||(U32)(now-gm_cv_at)>30000u)){gm_cv_env_release();gm_cv_state=GM_CV_IDLE;}}
static void gm_cv_close(void){gm_cv_close_wave();if(gm_cv_state==GM_CV_SPEAKING||gm_cv_state==GM_CV_SENDING)gm_cv_env_release();gm_cv_state=GM_CV_IDLE;}

/* ---- the answer: "text=<answer>\n" (UTF-8) then 16-bit mono PCM ----
 * 1 when well formed; *offset = first PCM byte, *frames = whole samples. */
static int gm_cv_parse_reply(const unsigned char*b,U32 n,W*text,U32 cap,U32*offset,U32*frames){U32 e=0,len;
 while(e<n&&e<2048&&b[e]!='\n')e++;
 if(e>=n||b[e]!='\n'||e<5||b[0]!='t'||b[1]!='e'||b[2]!='x'||b[3]!='t'||b[4]!='=')return 0;
 len=e-5;if(len&&b[e-1]=='\r')len--;gn_utf8_to_w((const char*)b+5,len,text,cap);
 *offset=e+1;*frames=(n-e-1)/2;return len>0;}   /* text answers (toast); any PCM after it is ignored */
#endif
