
typedef unsigned int U32;typedef unsigned short W;typedef void *H;typedef int(*GETTER)(void);
#define L(s) ((const W*)L##s)
U32 now=100,transport=1;W lastlog[220];int logcount;
static void logline(const W *s){int i=0;while(s[i]&&i<219){lastlog[i]=s[i];i++;}lastlog[i]=0;logcount++;}
static H GetModuleHandleW(const W *n){return (H)1;}
static void *GetProcAddressW(H,const W*);
static void *oemexport(H m,const W*n){return m?GetProcAddressW(m,n):0;}
static int controller_transport(void){return transport;}
static U32 GetTickCount(void){return now;}
/* Experimental OEM TTS route with explicit device1, PCMmono16/22000Hz.
 * No registrations replaced and no messages consumed. Unknown navigation
 * ownership suppresses sounds until a real END notification is observed.
 * ACKs have no request ID: simultaneous external requests remain ambiguous. */
typedef U32 (*EARCONCOUNT)(void);
typedef U32 (*EARCONCAPS)(U32,void*,U32);
typedef U32 (*EARCONOPEN)(H*,U32,const void*,U32,U32,U32);
typedef U32 (*EARCONHEADER)(H,void*,U32);
typedef U32 (*EARCONHANDLE)(H);
typedef void (*EARCONSEND)(U32,U32,U32,const void*);
typedef struct{unsigned short tag,channels;U32 rate,bytes;unsigned short align,bits,extra;} EARCONFMT;
typedef struct{void *data;U32 length,recorded,user;volatile U32 flags;U32 loops;void *next;U32 reserved;} EARCONHDR;
typedef struct{U32 identifier,size;const unsigned char *data;} EARCONCOPY;
static EARCONCOUNT ear_count;
static EARCONCAPS ear_caps;
static EARCONOPEN ear_open;
static EARCONHEADER ear_prepare,ear_unprepare,ear_write;
static EARCONHANDLE ear_reset,ear_close_wave;
static EARCONSEND ear_send;
static GETTER ear_voice,ear_call,ear_sound_known,ear_call_known;
static EARCONFMT ear_format={1,1,22000,44000,2,16,0};
static EARCONHDR ear_header;
static short ear_pcm[22000];
static H ear_wave;
/* 0idle,1start ACK pending,2playing,3end ACK pending */
static int ear_state,ear_ready,ear_nav_known,ear_nav_busy,ear_owned,ear_closing;
static U32 ear_deadline,ear_frames;
static int earcon_due(U32 now){return (int)(now-ear_deadline)>=0;}
static int earcon_guard(void){
 return ear_sound_known&&ear_sound_known()==1&&ear_call_known&&ear_call_known()==1&&ear_voice&&ear_voice()==0&&ear_call&&ear_call()==0;
}
static void earcon_cleanup_wave(void){
 if(!ear_wave)return;
 ear_reset(ear_wave);ear_unprepare(ear_wave,&ear_header,sizeof(ear_header));
 if(ear_close_wave(ear_wave)){ear_ready=0;logline(L("Earcon PCM close failed; future PCM requests disabled."));return;}
 ear_wave=0;ear_header.flags=0;
}
static void earcon_send_end(U32 now){
 unsigned char end=3;
 earcon_cleanup_wave();
 if(ear_owned&&ear_send){ear_send(0xd0,0xfd,1,&end);ear_state=3;ear_deadline=now+3000;logline(L("Earcon route END submitted; waiting for ACK."));}
 else{ear_state=0;ear_nav_known=0;ear_nav_busy=1;}
}
static void earcon_init(void){
#ifndef AZERA_STANDALONE
 H core=GetModuleHandleW(L("coredll.dll")),sound=GetModuleHandleW(L("LibSound.dll")),tmu=GetModuleHandleW(L("LibTMU.dll"));
 unsigned char caps[84]={0};H query=0;
 ear_count=(EARCONCOUNT)oemexport(core,L("waveOutGetNumDevs"));ear_caps=(EARCONCAPS)oemexport(core,L("waveOutGetDevCaps"));
 ear_open=(EARCONOPEN)oemexport(core,L("waveOutOpen"));ear_prepare=(EARCONHEADER)oemexport(core,L("waveOutPrepareHeader"));
 ear_unprepare=(EARCONHEADER)oemexport(core,L("waveOutUnprepareHeader"));ear_write=(EARCONHEADER)oemexport(core,L("waveOutWrite"));
 ear_reset=(EARCONHANDLE)oemexport(core,L("waveOutReset"));ear_close_wave=(EARCONHANDLE)oemexport(core,L("waveOutClose"));
 ear_send=(EARCONSEND)oemexport(GetModuleHandleW(L("LibComm.dll")),L("lCommSendData"));
 ear_voice=(GETTER)oemexport(sound,L("lSoundGetVUIStatus"));ear_sound_known=(GETTER)oemexport(sound,L("lSoundGetBasicStatusReceived"));
 ear_call=(GETTER)oemexport(tmu,L("ITMUGetIsBTCall"));ear_call_known=(GETTER)oemexport(tmu,L("lTMUGetReceiveBasicStatus"));
 ear_ready=ear_count&&ear_caps&&ear_open&&ear_prepare&&ear_unprepare&&ear_write&&ear_reset&&ear_close_wave&&ear_send;
 if(ear_ready)ear_ready=!ear_wave&&ear_count()>1&&ear_caps(1,caps,sizeof(caps))==0&&ear_open(&query,1,&ear_format,0,0,1)==0;
 logline(ear_ready?L("Earcon device1 PCM query passed; route idle must be observed."):L("Earcon device1 PCM unavailable; sound suppressed."));
#endif
 /* Do not force navigation idle on every opening. Preserve observer history. */
 if(!ear_state)ear_closing=0;
}
static void earcon_request(const short *pcm,U32 frames){
 U32 i;unsigned char start=2;
 if(!ear_ready){logline(L("Earcon suppressed: device1 PCM/API unavailable."));return;}
 if(!pcm||!frames||frames>22000){logline(L("Earcon suppressed: invalid PCM buffer."));return;}
 if(ear_state){logline(L("Earcon suppressed: earlier route request still active."));return;}
 if(!ear_nav_known){logline(L("Earcon suppressed: navigation route unknown until OEM END."));return;}
 if(ear_nav_busy){logline(L("Earcon suppressed: OEM navigation audio busy."));return;}
 if(!earcon_guard()){logline(L("Earcon suppressed: voice/call status unknown or busy."));return;}
 if(!controller_transport()){logline(L("Earcon suppressed: OEM controller unavailable."));return;}
 for(i=0;i<frames;i++)ear_pcm[i]=pcm[i];
 ear_frames=frames;ear_closing=0;ear_owned=0;ear_state=1;ear_deadline=GetTickCount()+3000;
 ear_send(0xd0,0xfd,1,&start);logline(L("Earcon route START submitted; waiting for ACK."));
}
static void earcon_play(U32 now){
 U32 result;
 ear_owned=1;ear_nav_known=1;ear_nav_busy=1;
 if(ear_closing||!earcon_guard()){earcon_send_end(now);return;}
 ear_header.data=ear_pcm;ear_header.length=ear_frames*2;ear_header.recorded=0;ear_header.user=0;ear_header.flags=0;ear_header.loops=0;ear_header.next=0;ear_header.reserved=0;
 result=ear_open(&ear_wave,1,&ear_format,0,0,0);
 if(!result)result=ear_prepare(ear_wave,&ear_header,sizeof(ear_header));
 if(!result)result=ear_write(ear_wave,&ear_header,sizeof(ear_header));
 if(result){logline(L("Earcon device1 PCM submission failed."));earcon_send_end(now);return;}
 ear_state=2;ear_deadline=now+ear_frames*1000/22000+1500;
 logline(L("Earcon device1 PCM submitted after route ACK; audibility unverified."));
}
static void earcon_observe(U32 message,U32 lParam){
 const EARCONCOPY *copy;const unsigned char *p;U32 now;
 if(message!=0x4a||!lParam)return;
 copy=(const EARCONCOPY*)lParam;
 if(copy->identifier||copy->size<3||copy->size>256||!copy->data)return;
 p=copy->data;if(p[0]!=0xd0||p[1]+2!=copy->size||(p[2]!=0x12&&p[2]!=0x13))return;
 now=GetTickCount();
 if(p[2]==0x12){
  if(ear_state==1&&!earcon_due(now))earcon_play(now);
  else if(!ear_owned){ear_nav_known=1;ear_nav_busy=1;logline(L("OEM TTS START observed; earcons held."));}
 }else{
  ear_nav_known=1;ear_nav_busy=0;
  if(ear_state){earcon_cleanup_wave();ear_state=0;ear_owned=0;ear_closing=0;}
  logline(L("OEM TTS END observed; route idle is now known."));
 }
}
static void earcon_update(U32 now){
 if(ear_state==2){
  if(!earcon_guard()||ear_closing||(ear_header.flags&1)||earcon_due(now))earcon_send_end(now);
 }else if((ear_state==1||ear_state==3)&&earcon_due(now)){
  logline(L("Earcon route ACK timeout; ownership unavailable, no foreign END sent."));
  earcon_cleanup_wave();ear_state=0;ear_owned=0;ear_nav_known=0;ear_nav_busy=1;
 }
}
static void earcon_close(void){
 ear_closing=1;
 if(ear_owned&&ear_state!=3)earcon_send_end(GetTickCount());
 else if(ear_state==1)logline(L("Earcon closing with START pending; late ACK will release route."));
 else earcon_cleanup_wave();
}

int knownsound=1,knowncall=1,voicebusy=0,callbusy=0,countdev=2,queryfail=0,failstage=0,missing=0;
int querycount,opencount,preparecount,writecount,resetcount,closecount,badabi,firstsample;
int sendcount,lastdevice,lastfunction,lastlength,lastpayload;
short input[22001]={10,20,30};
unsigned char packet[4]={0xd0,1,0x13,0};EARCONCOPY envelope={0,3,packet};
U32 countfn(void){return countdev;}
U32 capsfn(U32 d,void*p,U32 size){if(d!=1||size!=84)badabi++;return 0;}
U32 openfn(H*h,U32 d,const void*p,U32 cb,U32 instance,U32 flags){const EARCONFMT*f=p;if(d!=1||f->tag!=1||f->channels!=1||f->rate!=22000||f->bits!=16||f->align!=2||f->bytes!=44000||cb||instance)badabi++;if(flags==1){querycount++;return queryfail;}if(flags)badabi++;opencount++;if(failstage==1)return 1;*h=(H)900;return 0;}
U32 preparefn(H h,void*p,U32 n){if(h!=(H)900||n!=32)badabi++;preparecount++;((EARCONHDR*)p)->flags=2;return failstage==2;}
U32 writefn(H h,void*p,U32 n){EARCONHDR*header=p;if(h!=(H)900||n!=32)badabi++;firstsample=((short*)header->data)[0];writecount++;return failstage==3;}
U32 unpreparefn(H h,void*p,U32 n){if(h!=(H)900||n!=32)badabi++;return 0;}
U32 resetfn(H h){if(h!=(H)900)badabi++;resetcount++;ear_header.flags|=1;return 0;}
U32 closefn(H h){if(h!=(H)900)badabi++;closecount++;return failstage==4;}
void sendfn(U32 d,U32 f,U32 n,const void*p){sendcount++;lastdevice=d;lastfunction=f;lastlength=n;lastpayload=*(const unsigned char*)p;}
int voicefn(void){return voicebusy;}int callfn(void){return callbusy;}int soundknownfn(void){return knownsound;}int callknownfn(void){return knowncall;}
int equal(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void *GetProcAddressW(H h,const W*n){if(missing)return 0;
#define MATCH(s,fn) if(equal(n,L(s)))return (void*)fn;
MATCH("waveOutGetNumDevs",countfn) MATCH("waveOutGetDevCaps",capsfn) MATCH("waveOutOpen",openfn)
MATCH("waveOutPrepareHeader",preparefn) MATCH("waveOutUnprepareHeader",unpreparefn) MATCH("waveOutWrite",writefn)
MATCH("waveOutReset",resetfn) MATCH("waveOutClose",closefn) MATCH("lCommSendData",sendfn)
MATCH("lSoundGetVUIStatus",voicefn) MATCH("lSoundGetBasicStatusReceived",soundknownfn)
MATCH("ITMUGetIsBTCall",callfn) MATCH("lTMUGetReceiveBasicStatus",callknownfn)
return 0;}
void Entry(void){earcon_init();}void Request(void){earcon_request(input,3);}void Oversize(void){earcon_request(input,22001);}
void Observe(void){earcon_observe(0x4a,(U32)&envelope);}void Update(void){earcon_update(now);}void Close(void){earcon_close();}
void Done(void){ear_header.flags|=1;}
