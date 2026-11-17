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
 music_raw[2]=phase<beat/2?40:12;music_raw[3]=phase<beat/2?30:8;
 if((U32)(now-last_beat)>=beat){last_beat=now-(now%beat);music_strum_from=music_strum;music_last_strum=now;music_strum_seen=1;music_treble_flux=30;}
 music_frame_at=now;music_have_frame=music_available=1;}
/* home: the K.K. scene is on screen; groove: a factory music source (radio,
 * Bluetooth audio, CD, AUX...) is playing. Called from the UI poll. */
static void kk_listen_poll(U32 now,int home,int groove){
 music_animate(now);
 if((U32)(now-kk_last_feed)<80u)return;kk_last_feed=now;
 if(kk_tap_feed(now)){kk_listen_source=1;return;}
 if(home&&groove){kk_groove(now);kk_listen_source=2;return;}
 kk_listen_source=0;}
