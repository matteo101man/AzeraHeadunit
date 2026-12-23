/* ARM harness for ui/cloud-voice.c (validate-cloud-voice.py): hold K.K. to
 * talk. waveIn, the cloud worker hand-off and the UI-sound player are
 * fixtures; the state machine, capture and answer parsing are the shipped code. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
void*memset(void*d,int c,unsigned n){unsigned char*p=d;while(n--)*p++=(unsigned char)c;return d;}
void*memcpy(void*d,const void*s,unsigned n){unsigned char*a=d;const unsigned char*b=s;while(n--)*a++=*b++;return d;}
/* 1.9.9: answers are text shown as a large toast (no speech); holding K.K. needs the ESP32 bridge */
enum{GM_TOAST_TEXT,GM_TOAST_VOLUME,GM_TOAST_ANSWER};
static int toasts;static U32 toast_kind;static W toast_text[240];
static void gm_toast_show(U32 kind,const W*t,U32 level){int i;(void)level;toast_kind=kind;for(i=0;i<239&&t[i];i++)toast_text[i]=t[i];toast_text[i]=0;toasts++;}
static void logline(const W*t){(void)t;}
static int bridge=1;static int gm_wifi_available(void){return bridge;}
#include "../ui/cloud-voice.c"
/* ---- waveIn fixture ---- */
static struct{int opened,closed,started,resets,queued,unprep;U32 rate,channels,bits,device;int fail_open;GM_CV_WHDR*q[16];int nq;short level;} M;
static U32 w_open(H*h,U32 dev,const GM_CV_WFMT*f,U32 a,U32 b,U32 c){(void)a;(void)b;(void)c;if(M.fail_open)return 4;M.opened++;M.device=dev;M.rate=f->rate;M.channels=f->channels;M.bits=f->bits;*h=(H)0x1234;return 0;}
static U32 w_hdr(H h,GM_CV_WHDR*x,U32 n){(void)h;(void)n;x->flags|=2;return 0;}
static U32 w_unhdr(H h,GM_CV_WHDR*x,U32 n){(void)h;(void)n;x->flags&=~2u;M.unprep++;return 0;}
static U32 w_add(H h,GM_CV_WHDR*x,U32 n){(void)h;(void)n;if(M.nq<16)M.q[M.nq++]=x;M.queued++;return 0;}
static U32 w_start(H h){(void)h;M.started++;return 0;}
static U32 w_reset(H h){int i;(void)h;M.resets++;for(i=0;i<M.nq;i++){M.q[i]->flags|=1;M.q[i]->recorded=0;}M.nq=0;return 0;}
static U32 w_close(H h){(void)h;M.closed++;return 0;}
/* the microphone fills the oldest queued block */
static int mic_block(void){GM_CV_WHDR*x;int i;short*d;if(!M.nq)return 0;x=M.q[0];for(i=1;i<M.nq;i++)M.q[i-1]=M.q[i];M.nq--;
 d=(short*)x->data;for(i=0;i<(int)(x->size/2);i++)d[i]=(short)(M.level+i);x->recorded=x->size;x->flags|=1;return 1;}
/* ---- environment fixture ---- */
static int env_ready=1,env_mic=1,env_accept=1,env_reply,kk_paused,releases,sends;static U32 sent_samples;static const short*sent_pcm;
static const W*why_text=0;static W last_note[80];static int notes;
static short answer[22050];static const W answer_text[]={'4','2',0};
static int gm_cv_env_ready(const W**why){if(!env_ready){*why=why_text;return 0;}return 1;}
static int gm_cv_env_mic_free(void){return env_mic;}
static void gm_cv_env_kk_pause(U32 now){(void)now;kk_paused++;}
static short recording[GM_CV_MAX];static short*gm_cv_env_buffer(void){return recording;}
static int gm_cv_env_bind(void){gm_cv_in_open=w_open;gm_cv_in_hdr=w_hdr;gm_cv_in_unhdr=w_unhdr;gm_cv_in_add=w_add;gm_cv_in_start=w_start;gm_cv_in_reset=w_reset;gm_cv_in_close=w_close;return 1;}
static int gm_cv_env_send(const short*pcm,U32 n){if(!env_accept)return 0;sends++;sent_samples=n;sent_pcm=pcm;return 1;}
static int gm_cv_env_reply(const short**pcm,U32*frames,const W**text){if(!env_reply)return 0;if(env_reply<0){*text=L("no answer (test)");return -1;}*pcm=answer;*frames=22050;*text=answer_text;return 1;}
static void gm_cv_env_release(void){releases++;}
static void gm_cv_env_note(const W*t){int i;for(i=0;i<79&&t[i];i++)last_note[i]=t[i];last_note[i]=0;notes++;}
static const short*played;static U32 played_frames,played_rate;static int playing;
static void gm_sfx_play_pcm(const short*p,U32 f,U32 r){played=p;played_frames=f;played_rate=r;playing=1;}
static int gm_sfx_voice_playing(void){return playing;}

static U32 checks;
#define CHECK(x) do{checks++;if(!(x))return __LINE__;}while(0)
static int starts(const W*a,const char*b){while(*b&&*a==(W)*b){a++;b++;}return !*b;}
static void reset(void){unsigned i;for(i=0;i<sizeof M;i++)((char*)&M)[i]=0;env_ready=env_mic=env_accept=1;env_reply=0;kk_paused=releases=sends=0;sent_samples=0;notes=0;playing=0;played_frames=0;gm_cv_close();releases=0;gm_cv_requests=gm_cv_answers=gm_cv_refusals=0;}
U32 Run(void){U32 t=1000;int i;
 /* 1. a short tap is still the old K.K. tap */
 reset();gm_cv_press(500,300,t);gm_cv_poll(t+300);CHECK(gm_cv_state==GM_CV_PRESSED);CHECK(gm_cv_release(t+400)==0&&gm_cv_state==GM_CV_IDLE&&!M.opened);
 /* 2. a drag cancels the hold */
 reset();gm_cv_press(500,300,t);gm_cv_move(520,300);gm_cv_poll(t+1000);CHECK(gm_cv_state==GM_CV_IDLE&&!M.opened&&gm_cv_release(t+1100)==0);
 /* 3. holding 700 ms opens the microphone: 16 kHz mono 16-bit; K.K. lets go of it first */
 reset();t=5000;gm_cv_press(480,260,t);gm_cv_poll(t+699);CHECK(!M.opened);gm_cv_poll(t+700);
 CHECK(gm_cv_state==GM_CV_RECORDING&&M.opened==1&&M.started==1&&M.rate==16000&&M.channels==1&&M.bits==16&&M.device==0xffffffffu&&kk_paused==1&&M.queued==GM_CV_BLOCKS);
 CHECK(gm_cv_mic_busy()&&gm_cv_busy()&&starts(last_note,"Listening"));
 /* 4. blocks are collected and re-queued */
 M.level=100;for(i=0;i<20;i++){mic_block();gm_cv_poll(t+700+(U32)i*64);}CHECK(gm_cv_samples==20*GM_CV_BLOCK&&gm_cv_pcm[0]==100&&gm_cv_pcm[GM_CV_BLOCK]==100&&M.nq==GM_CV_BLOCKS);
 /* 5. letting go sends it (the tap is consumed) */
 CHECK(gm_cv_release(t+2100)==1);CHECK(M.resets==1&&M.closed==1&&M.unprep==GM_CV_BLOCKS&&!gm_cv_mic_busy());
 CHECK(sends==1&&sent_samples==20*GM_CV_BLOCK&&sent_pcm==gm_cv_pcm&&gm_cv_state==GM_CV_SENDING&&starts(last_note,"K.K. is thinking"));
 /* 6. the button is disabled while the request runs: taps and holds on K.K. are swallowed */
 gm_cv_press(500,300,t+3000);gm_cv_poll(t+4000);CHECK(gm_cv_release(t+4100)==1&&M.opened==1&&sends==1&&starts(last_note,"K.K. is still answering"));
 CHECK(gm_cv_release(t+4200)==0);   /* a tap elsewhere (no press on K.K.) is not touched */
  env_reply=1;toasts=0;gm_cv_poll(t+5000);   /* 7. the answer is shown as a large toast; nothing is played */
 CHECK(gm_cv_state==GM_CV_IDLE&&!playing&&toasts==1&&toast_kind==GM_TOAST_ANSWER&&toast_text[0]=='4'&&toast_text[1]=='2'&&releases==1&&gm_cv_answers==1);
 /* 7b. without the ESP32 bridge, holding K.K. is just the old tap: no microphone, no request */
 reset();bridge=0;gm_cv_press(500,300,t+6000);gm_cv_poll(t+7000);CHECK(gm_cv_state==GM_CV_IDLE&&!M.opened&&gm_cv_release(t+7100)==0&&!sends);bridge=1;
 /* 8. 8 s limit: sent even before letting go; the release afterwards is still consumed */
 reset();t=50000;env_reply=0;gm_cv_press(500,300,t);gm_cv_poll(t+700);M.level=7;
 for(i=0;i<200&&gm_cv_state==GM_CV_RECORDING;i++){mic_block();gm_cv_poll(t+700+(U32)i*40);}
 CHECK(gm_cv_state==GM_CV_SENDING&&sends==1&&sent_samples<=GM_CV_MAX&&sent_samples>=GM_CV_MAX-GM_CV_BLOCK);CHECK(gm_cv_release(t+9000)==1);
 env_reply=-1;gm_cv_poll(t+9100);CHECK(gm_cv_state==GM_CV_IDLE&&releases==1&&starts(last_note,"no answer"));
 /* 9. refusals: no internet, microphone busy, microphone failing; the release is consumed */
 reset();env_ready=0;why_text=L("K.K. needs Wi-Fi");gm_cv_press(500,300,t);gm_cv_poll(t+700);CHECK(gm_cv_state==GM_CV_REFUSED&&!M.opened&&starts(last_note,"K.K. needs Wi-Fi")&&gm_cv_refusals==1);CHECK(gm_cv_release(t+800)==1&&gm_cv_state==GM_CV_IDLE);
 reset();env_mic=0;gm_cv_press(500,300,t);gm_cv_poll(t+700);CHECK(gm_cv_state==GM_CV_REFUSED&&!M.opened&&starts(last_note,"The microphone is busy"));gm_cv_release(t+800);
 reset();M.fail_open=1;gm_cv_press(500,300,t);gm_cv_poll(t+700);CHECK(gm_cv_state==GM_CV_REFUSED&&starts(last_note,"The microphone could not"));gm_cv_release(t+800);
 /* 10. too short to send */
 reset();gm_cv_press(500,300,t);gm_cv_poll(t+700);mic_block();gm_cv_poll(t+770);CHECK(gm_cv_release(t+800)==1&&!sends&&gm_cv_state==GM_CV_IDLE&&starts(last_note,"Keep holding"));
 /* 11. the worker cannot take it; no answer in time */
 reset();env_accept=0;gm_cv_press(500,300,t);gm_cv_poll(t+700);for(i=0;i<10;i++){mic_block();gm_cv_poll(t+710+(U32)i);}gm_cv_release(t+900);CHECK(gm_cv_state==GM_CV_IDLE&&!sends&&starts(last_note,"K.K. can't send"));
 reset();gm_cv_press(500,300,t);gm_cv_poll(t+700);for(i=0;i<10;i++){mic_block();gm_cv_poll(t+710+(U32)i);}gm_cv_release(t+900);CHECK(gm_cv_state==GM_CV_SENDING);
 gm_cv_poll(t+900+GM_CV_WAIT_MS);CHECK(gm_cv_state==GM_CV_SENDING);gm_cv_poll(t+901+GM_CV_WAIT_MS);CHECK(gm_cv_state==GM_CV_IDLE&&releases==1&&starts(last_note,"K.K. got no answer"));
 /* 12. the answer format: "text=...\n" then 16-bit PCM */
 {static const unsigned char a[]={'t','e','x','t','=','H','i',' ','\xc3','\xa9','\r','\n',1,0,2,0,3,0,9};W w[16];U32 off=0,fr=0;
  CHECK(gm_cv_parse_reply(a,sizeof a,w,16,&off,&fr)==1&&off==12&&fr==3&&w[0]=='H'&&w[2]==' '&&w[3]==0xe9&&w[4]==0);
  CHECK(!gm_cv_parse_reply((const unsigned char*)"txt=a\n\1\0",8,w,16,&off,&fr));CHECK(!gm_cv_parse_reply((const unsigned char*)"text=no newline",15,w,16,&off,&fr));
  CHECK(gm_cv_parse_reply((const unsigned char*)"text=only\n",10,w,16,&off,&fr)==1&&fr==0&&w[0]=='o');   /* 1.9.9: text-only answers are the normal reply */
  CHECK(!gm_cv_parse_reply((const unsigned char*)"text=\n",6,w,16,&off,&fr));}   /* an empty answer is not */
 /* 13. closing the app mid-recording releases the microphone */
 reset();gm_cv_press(500,300,t);gm_cv_poll(t+700);CHECK(M.opened==1);gm_cv_close();CHECK(M.closed==1&&gm_cv_state==GM_CV_IDLE&&!gm_cv_mic_busy());
 return 0;}
U32 Count(void){return checks;}
