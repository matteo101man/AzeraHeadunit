/* Playback-only observer for the exact recovered LibMMCodec build.
 * ReadProcessMemory copies samples into our storage; no driver/OEM writes,
 * no borrowed pointers retained, no microphone input, no new output stream. */
extern H OpenProcess(U32,int,U32);
extern int ReadProcessMemory(H,const void*,void*,U32,U32*);
#include "music-spectrum-tables.h"
#include "music-codec-anchors.h"
#define MUSIC_N 1024
typedef struct {U32 data,size,recorded,user,flags,loops,next,reserved;} MUSICHDR;
typedef struct {U32 type,value,pad[2];} MUSICTIME;
static U32 (*music_position_api)(H,MUSICTIME*,U32);
static H music_process,music_module,music_wave;
static U32 music_base;
static U32 music_last_probe,music_last_read,music_last_position,music_position_at;
static int music_verified,music_have_position,music_available,music_have_frame;
static int music_re[MUSIC_N],music_im[MUSIC_N];
static short music_pcm[MUSIC_N*2];
static int music_band[6],music_raw[6],music_previous[6];
static U32 music_frame_at,music_last_strum;
static int music_strum,music_strum_from,music_treble_flux;
static int music_strum_seen;
static int music_read(U32 address,void*out,U32 size){U32 got=0;
 return music_process&&address&&size&&ReadProcessMemory(music_process,(void*)address,out,size,&got)&&got==size;
}
static void music_clear(void){int i;music_available=music_have_frame=0;
 music_strum=music_strum_from=music_treble_flux=0;
 music_strum_seen=0;
 for(i=0;i<6;i++)music_band[i]=music_raw[i]=music_previous[i]=0;
}
static void music_close(void){if(music_process)CloseHandle(music_process);
 music_process=music_module=music_wave=0;music_base=0;music_verified=music_have_position=0;music_clear();
}
static int music_verify(U32 base){unsigned char bytes[16];U32 i,j,pointer;
 for(i=0;i<sizeof music_anchors/sizeof music_anchors[0];i++){
  if(!music_read(base+music_anchors[i].rva,bytes,16))return 0;
  for(j=0;j<16;j++)if(bytes[j]!=music_anchors[i].bytes[j])return 0;
 }
 if(!music_read(base+0x16670,&pointer,4)||pointer!=base+0x5259f8)return 0;
 if(!music_read(base+0x16674,&pointer,4)||pointer!=base+0x140c78)return 0;
 return 1;
}
static void music_fft(void){int i,j=0,k,len;
 for(i=1;i<MUSIC_N;i++){int bit=MUSIC_N>>1,t;
  while(j&bit){j^=bit;bit>>=1;}j^=bit;
  if(i<j){t=music_re[i];music_re[i]=music_re[j];music_re[j]=t;
   t=music_im[i];music_im[i]=music_im[j];music_im[j]=t;}
 }
 for(len=2;len<=MUSIC_N;len<<=1){int half=len>>1,step=MUSIC_N/len;
  for(i=0;i<MUSIC_N;i+=len)for(j=0;j<half;j++){
   int angle=j*step,wr=music_cos[angle],wi=-music_sin[angle];
   int a=i+j,b=a+half;
   int tr=(wr*music_re[b]-wi*music_im[b])/32768;
   int ti=(wr*music_im[b]+wi*music_re[b])/32768;
   k=music_re[a];music_re[a]=(k+tr)/2;music_re[b]=(k-tr)/2;
   k=music_im[a];music_im[a]=(k+ti)/2;music_im[b]=(k-ti)/2;
  }
 }
}
__attribute__((used,noinline)) void music_analyze(const short*pcm,U32 frames,U32 rate,U32 channels,U32 now){
 static const U32 edges[7]={35,180,500,1400,4000,8000,24001};
 U32 i,b;int means[2]={0,0},peak[6]={0},flux[6]={0};
 if(frames!=MUSIC_N||rate<8000||rate>48000||(channels!=1&&channels!=2))return;
 /* Choose the stronger FFT bin across stereo channels, so out-of-phase
  * stereo cannot cancel the visualization. Fixed Hann + radix-2 FFT. */
 for(b=0;b<channels;b++){
  for(i=0;i<MUSIC_N;i++)means[b]+=pcm[i*channels+b];means[b]/=MUSIC_N;
  for(i=0;i<MUSIC_N;i++){
   music_re[i]=((int)pcm[i*channels+b]-means[b])*music_hann[i]/32768;
   music_im[i]=0;
  }music_fft();
  for(i=1;i<MUSIC_N/2;i++){
   U32 frequency=i*rate/MUSIC_N;int r=music_re[i],im=music_im[i],mag;
   mag=(r<0?-r:r)+(im<0?-im:im);
   for(U32 band=0;band<6;band++)if(frequency>=edges[band]&&frequency<edges[band+1]&&mag>peak[band])peak[band]=mag;
  }
 }
 for(i=0;i<6;i++){
  int target=peak[i]<32?0:peak[i]/16;if(target>255)target=255;
  flux[i]=target>music_previous[i]?target-music_previous[i]:0;
  music_previous[i]=music_raw[i]=target;
 }
 music_treble_flux=flux[1]+flux[2]+flux[3];
 if(music_treble_flux>25&&(!music_strum_seen||now-music_last_strum>=140)){
  music_strum_from=music_strum;music_last_strum=now;music_strum_seen=1;
 }
 music_frame_at=now;music_have_frame=music_available=1;
}
/* Q8 smoothstep lerp: zero velocity at the top, bottom and resting pose. */
static int music_ease(U32 elapsed,U32 duration){int t;
 if(elapsed>=duration)return 256;t=(int)(elapsed*256/duration);
 return t*t*(768-2*t)/65536;
}
static void music_animate(U32 now){int i;U32 age;
 if(!music_have_frame||now-music_frame_at>300){music_clear();return;}
 for(i=0;i<6;i++){
  if(music_raw[i]>music_band[i])music_band[i]+=(music_raw[i]-music_band[i]+1)/2;
  else music_band[i]=(music_band[i]*7+music_raw[i])/8;
 }
 age=now-music_last_strum;
 /* Quick 140ms downstroke and relaxed 240ms return. A new attack starts
  * from the visible pose, never teleporting the wrist back to the top. */
 if(!music_strum_seen||age>=380)music_strum=0;
 else if(age<140)music_strum=music_strum_from+(256-music_strum_from)*music_ease(age,140)/256;
 else music_strum=256-256*music_ease(age-140,240)/256;
}
static int music_snapshot(U32 now){
 U32 state[3],wave,after,position,frame_bytes,index,offset,left,copied=0,i;
 MUSICHDR headers[4],verify[4];MUSICTIME time={4,0,{0,0}};
 U32 base=music_base;
 if(!music_read(base+0x525a7c,&wave,4)||!wave||
    !music_read(base+0x140ca0,state,12)||
    !music_read(base+0x5259fc,headers,sizeof headers))return 0;
 U32 rate=state[1],channels=(state[0]==0x43||state[0]==0x41||state[0]==0x40)?2:state[2];
 if(rate<8000||rate>48000||(channels!=1&&channels!=2))return 0;
 frame_bytes=channels*2;
 for(i=0;i<4;i++)if(!headers[i].data||headers[i].size!=0x4800||(headers[i].flags&0x12)!=0x12)return 0;
 if(music_position_api((H)wave,&time,sizeof time))return 0;
 if(time.type==2)position=time.value*frame_bytes;else if(time.type==4)position=time.value;else return 0;
 if(music_wave!=(H)wave){music_clear();music_have_position=0;music_wave=(H)wave;}
 if(music_have_position&&position==music_last_position){
  if(now-music_position_at>300)music_clear();return 0;
 }
 music_have_position=1;music_last_position=position;music_position_at=now;
 index=(position/0x4800)&3;offset=(position%0x4800)/frame_bytes*frame_bytes;
 left=MUSIC_N*frame_bytes;
 while(left){U32 take=0x4800-offset;if(take>left)take=left;
  if(!music_read(headers[index].data+offset,(unsigned char*)music_pcm+copied,take))return 0;
  copied+=take;left-=take;offset=0;index=(index+1)&3;
 }
 /* Reject stream teardown/refill races instead of retaining OEM pointers. */
 if(!music_read(base+0x525a7c,&after,4)||after!=wave||
    !music_read(base+0x5259fc,verify,sizeof verify))return 0;
 for(i=0;i<4;i++)if(verify[i].data!=headers[i].data||verify[i].size!=headers[i].size||
    (verify[i].flags&0x12)!=0x12)return 0;
 music_analyze(music_pcm,MUSIC_N,rate,channels,now);return 1;
}
static void music_update(U32 now){H module;
 music_animate(now);
 if(now-music_last_read<80)return;music_last_read=now;
 /* Read actual source authority: decoder activity alone does not establish
  * that its audio is the currently selected music source. */
 if(!(controller_authority==0x0a||(controller_authority>=0x13&&controller_authority<=0x16))){
  music_have_position=0;music_clear();return;
 }
 module=GetModuleHandleW(L("LibMMCodec.dll"));
 if(!module){music_verified=0;music_module=0;music_have_position=0;music_wave=0;music_clear();return;}
 if(!music_process){U32 pid=0;GetWindowThreadProcessId(app,&pid);
  if(pid)music_process=OpenProcess(0x10,0,pid);
 }
 if(!music_position_api){H core=GetModuleHandleW(L("coredll.dll"));
  music_position_api=(void*)GetProcAddressW(core,L("waveOutGetPosition"));
 }
 if(!music_process||!music_position_api)return;
 if(module!=music_module){music_verified=0;music_module=module;music_base=0;music_have_position=0;music_clear();}
 if(!music_verified){if(now-music_last_probe<2000)return;music_last_probe=now;
  /* CE HMODULE is an opaque kernel handle, not an image base. This exact
   * original export has RVA 0x138e0. Four code anchors verify the derived base. */
  U32 export_address=(U32)GetProcAddressW(module,L("lmmCodecGetImageWidth"));
  if(export_address<0x138e0)return;music_base=export_address-0x138e0;
  music_verified=music_verify(music_base);if(!music_verified)return;
 }
 if(!music_snapshot(now)&&music_have_frame&&now-music_frame_at>300)music_clear();
 music_animate(now);
}

