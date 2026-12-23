/* What K.K. listens to: internal audio only (no microphone).
 *
 * AzeraAudio.Tap.v1 carries the exact samples G Market's own players send to
 * the speakers (USB music, iPhone mirror sound, karaoke); every ~80 ms the
 * newest 1024 frames, shifted back by the player's output latency so the
 * motion lines up with what is heard, go to music_analyze() (music-spectrum.c).
 *
 * Radio, Bluetooth audio and CD from the factory side are mixed inside the
 * SAF7730 audio DSP under the car's controller: those samples never reach a
 * CPU buffer the head unit can read (analysis/internal-audio report F-003: the
 * wave driver's line-in/CD selections are no-ops and it has no level readback).
 * For those sources K.K. plays a steady "groove" instead of reacting. */
#include "../runtime/audio-tap.h"
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
static AZERA_TAP*kk_tap;static H kk_tap_map;
static U32 kk_last_feed,kk_listen_source;   /* 0 none, 1 internal audio, 2 groove */
static short kk_frame[MUSIC_N];
static int kk_tap_feed(U32 now){U32 w,start,i;
 if(!kk_tap){if(!kk_tap_map)kk_tap_map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(AZERA_TAP),L("AzeraAudio.Tap.v1"));
  if(kk_tap_map)kk_tap=(AZERA_TAP*)MapViewOfFile(kk_tap_map,2,0,0,sizeof(AZERA_TAP));if(!kk_tap)return 0;}
 {U32 lat,played;
 if(kk_tap->magic!=AZERA_TAP_MAGIC||kk_tap->size!=sizeof(AZERA_TAP)||!kk_tap->heartbeat||(int)(now-kk_tap->heartbeat)>800||kk_tap->rate<8000||kk_tap->latency>AZERA_TAP_RING-2*MUSIC_N)return 0;
 /* latency was measured at the last write; playback has moved on since then */
 w=kk_tap->write;played=(U32)((now-kk_tap->heartbeat)*kk_tap->rate/1000u);lat=kk_tap->latency>played?kk_tap->latency-played:0;
 if(w<MUSIC_N+lat)return 0;
 start=w-lat-MUSIC_N;}                                     /* what is coming out of the speakers now */
 for(i=0;i<MUSIC_N;i++)kk_frame[i]=kk_tap->ring[(start+i)%AZERA_TAP_RING];
 music_analyze(kk_frame,MUSIC_N,kk_tap->rate,1,now);return 1;}
/* Groove for audio the head unit cannot hear: a relaxed 96 BPM strum with a
 * soft "ooh" on the off-beats, built as a synthetic band frame. */
static void kk_groove(U32 now){static U32 last_beat;int i,phase;U32 beat=625;
 phase=(int)(now%beat);
 for(i=0;i<6;i++)music_raw[i]=0;
 music_raw[2]=8;music_raw[3]=6;   /* hums: mouth stays closed (the real vocals cannot be heard, so moving lips could never match) */
 music_raw[1]=phase<beat/2?40:12;
 if((U32)(now-last_beat)>=beat){last_beat=now-(now%beat);music_strum_from=music_strum;music_last_strum=now;music_strum_seen=1;music_treble_flux=30;}
 music_frame_at=now;music_have_frame=music_available=1;}
/* ---- Car sources (radio, Bluetooth audio, CD, AUX): K.K. listens through the
 * head unit's microphone (AK5701 ADC, the one wave input device; the song from
 * the speakers is what it hears). Their samples never reach a CPU buffer
 * (report F-003), so this is the only way to "hear" them. Only on the home
 * screen while a car source plays, never during a call or a voice command
 * (the microphone is theirs then), released 2 s after it is no longer wanted.
 * 16 kHz mono, 1024-sample blocks, automatic gain (a cabin mic is far quieter
 * than decoded audio). Falls back to the steady groove if it cannot open. */
typedef struct{char*data;U32 size,recorded,user,flags,loops;void*next;U32 reserved;} KK_WHDR;
typedef struct{unsigned short tag,channels;U32 rate,bytes;unsigned short align,bits,extra;} KK_WFMT;
static U32(*kk_in_open)(H*,U32,const KK_WFMT*,U32,U32,U32);static U32(*kk_in_hdr)(H,KK_WHDR*,U32);static U32(*kk_in_unhdr)(H,KK_WHDR*,U32);
static U32(*kk_in_add)(H,KK_WHDR*,U32);static U32(*kk_in_start)(H);static U32(*kk_in_reset)(H);static U32(*kk_in_close)(H);
static H kk_mic;static KK_WHDR kk_mic_hdr[4];static short kk_mic_buf[4][MUSIC_N];static U32 kk_mic_failed_at,kk_mic_wanted_at,kk_mic_frame_at,kk_mic_logged;static int kk_mic_peak=2000;
static int bt_owner_available,bt_route_state_ready;static U32 bt_route_call_state;   /* scene.c (Bluetooth bridge state) */
static void kk_mic_close(void){U32 i;if(!kk_mic)return;kk_in_reset(kk_mic);for(i=0;i<4;i++)if(kk_mic_hdr[i].flags&2)kk_in_unhdr(kk_mic,&kk_mic_hdr[i],sizeof(KK_WHDR));kk_in_close(kk_mic);kk_mic=0;logline(L("K.K.: microphone released."));}
static int kk_mic_open(U32 now){static const KK_WFMT f={1,1,16000,32000,2,16,0};H core=GetModuleHandleW(L("coredll.dll"));U32 i,r;
 if(!kk_in_open){kk_in_open=(void*)oemexport(core,L("waveInOpen"));kk_in_hdr=(void*)oemexport(core,L("waveInPrepareHeader"));kk_in_unhdr=(void*)oemexport(core,L("waveInUnprepareHeader"));
  kk_in_add=(void*)oemexport(core,L("waveInAddBuffer"));kk_in_start=(void*)oemexport(core,L("waveInStart"));kk_in_reset=(void*)oemexport(core,L("waveInReset"));kk_in_close=(void*)oemexport(core,L("waveInClose"));}
 if(!kk_in_open||!kk_in_hdr||!kk_in_unhdr||!kk_in_add||!kk_in_start||!kk_in_reset||!kk_in_close)return 0;
 r=kk_in_open(&kk_mic,0xffffffffu,&f,0,0,0);
 if(r||!kk_mic){kk_mic=0;kk_mic_failed_at=now|1u;if(!kk_mic_logged){kk_mic_logged=1;logline(r==4?L("K.K.: microphone busy (another app); steady groove instead."):L("K.K.: microphone unavailable; steady groove instead."));}return 0;}
 for(i=0;i<4;i++){KK_WHDR*h=&kk_mic_hdr[i];h->data=(char*)kk_mic_buf[i];h->size=sizeof kk_mic_buf[i];h->recorded=h->user=h->flags=h->loops=h->reserved=0;h->next=0;
  if(kk_in_hdr(kk_mic,h,sizeof *h)||kk_in_add(kk_mic,h,sizeof *h)){kk_mic_close();kk_mic_failed_at=now|1u;return 0;}}
 if(kk_in_start(kk_mic)){kk_mic_close();kk_mic_failed_at=now|1u;return 0;}
 kk_mic_frame_at=now;logline(L("K.K.: listening to the car's music through the microphone."));return 1;}
/* 1 = a fresh microphone block was analysed */
static int kk_mic_feed(U32 now){U32 i,j;int fed=0;
 if(!kk_mic){if(kk_mic_failed_at&&now-kk_mic_failed_at<30000u)return 0;if(!kk_mic_open(now))return 0;}
 for(i=0;i<4;i++){KK_WHDR*h=&kk_mic_hdr[i];if(!(h->flags&1))continue;   /* WHDR_DONE */
  if(h->recorded==sizeof kk_mic_buf[i]){int pk=0,g;
   for(j=0;j<MUSIC_N;j++){int v=kk_mic_buf[i][j];if(v<0)v=-v;if(v>pk)pk=v;}
   kk_mic_peak=pk>kk_mic_peak?pk:kk_mic_peak-(kk_mic_peak>>6);if(kk_mic_peak<300)kk_mic_peak=300;   /* slow-decay peak; quiet cabin stays quiet */
   g=12000*16/kk_mic_peak;if(g>16*32)g=16*32;
   for(j=0;j<MUSIC_N;j++){int v=kk_mic_buf[i][j]*g/16;kk_frame[j]=(short)(v>32767?32767:v<-32768?-32768:v);}
   music_analyze(kk_frame,MUSIC_N,16000,1,now);fed=1;kk_mic_frame_at=now;}
  h->recorded=0;h->flags&=~1u;if(kk_in_add(kk_mic,h,sizeof *h)){kk_mic_close();kk_mic_failed_at=now|1u;return fed;}}
 if(!fed&&now-kk_mic_frame_at>2000u){kk_mic_close();kk_mic_failed_at=now|1u;logline(L("K.K.: microphone delivered nothing for 2 s; steady groove instead."));}
 return fed||now-kk_mic_frame_at<200u;}
/* Settings > Sound: "K.K. hears car music" (on unless kk-mic-off.txt is next to GMarket.exe) */
static int gm_boot_sibling(W*out,const W*name);   /* boot-health.c */
extern int DeleteFileW(const W*);
static int kk_mic_setting=-1;
static int kk_mic_on(void){W p[280];if(kk_mic_setting<0)kk_mic_setting=!(gm_boot_sibling(p,L("kk-mic-off.txt"))&&GetFileAttributesW(p)!=0xffffffffu);return kk_mic_setting;}
static void kk_mic_toggle(void){W p[280];H f;U32 n=0;int on=!kk_mic_on();if(!gm_boot_sibling(p,L("kk-mic-off.txt")))return;
 if(on)DeleteFileW(p);else{f=CreateFileW(p,0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,"off",3,&n,0);CloseHandle(f);}}
 kk_mic_setting=on;if(!on&&kk_mic)kk_mic_close();logline(on?L("K.K.: cabin microphone listening switched on."):L("K.K.: cabin microphone listening switched off."));}
static int gm_cv_mic_busy(void);static int gm_stt_mic_busy(void);static int gm_sfx_voice_frame(U32 now,short*out,U32 n);   /* ui/cloud-voice.c, ui/live-captions.c, ui/ui-sounds.c */
static int kk_mic_allowed(void){int vidle=gm_ui_voice.phase==GM_VC_EMPTY||gm_ui_voice.phase==GM_VC_IDLE||gm_ui_voice.phase==GM_VC_QUIESCED;
 int call=bt_owner_available&&bt_route_state_ready&&bt_route_call_state!=255;return vidle&&!call&&kk_mic_on()&&!gm_cv_mic_busy()&&!gm_stt_mic_busy();}
/* home: the K.K. scene is on screen; groove: a factory music source (radio,
 * Bluetooth audio, CD, AUX...) is playing. Called from the UI poll. */
static void kk_listen_poll(U32 now,int home,int groove){int want;
 music_animate(now);
 want=home&&groove&&kk_mic_allowed();if(want)kk_mic_wanted_at=now;
 if(kk_mic&&!want&&(now-kk_mic_wanted_at>2000u||!kk_mic_allowed()))kk_mic_close();   /* calls / voice get it back at once */
 if((U32)(now-kk_last_feed)<40u)return;kk_last_feed=now;   /* 40 ms: the mouth follows syllables, not phrases */
 if(gm_sfx_voice_frame(now,kk_frame,MUSIC_N)){music_analyze(kk_frame,MUSIC_N,22050,1,now);kk_listen_source=4;if(kk_mic)kk_mic_close();return;}   /* K.K. speaks the cloud's answer */
 if(kk_tap_feed(now)){kk_listen_source=1;if(kk_mic)kk_mic_close();return;}
 if(want&&kk_mic_feed(now)){kk_listen_source=3;return;}
 if(home&&groove){kk_groove(now);kk_listen_source=2;return;}
 kk_listen_source=0;}
