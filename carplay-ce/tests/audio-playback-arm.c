#include "audio-stream-arm.c"
#include "audio-playback.h"
CP_AUDIO_PLAYBACK play;
uint32_t lease=1,rate=44100,channels=2,device=1,fail,nohandle,synchronous,index,play_bytes=1408,playmeta[32],counts[6],format[5],driver_device,abi;
uint8_t play_input[CP_AUDIO_MAX],play_pcm[CP_AUDIO_MAX];
uint32_t waveOutOpen(uint32_t*h,uint32_t d,const CP_AUDIO_WAVE_FORMAT*f,uint32_t cb,uint32_t ctx,uint32_t flags){uint32_t i;counts[0]++;driver_device=d;for(i=0;i<18;i++)((uint8_t*)format)[i]=((const uint8_t*)f)[i];if(cb!=(uint32_t)cp_audio_play_callback||ctx!=(uint32_t)&play||flags!=0x30000)abi=1;if(!nohandle)*h=88;return fail==1?9:0;}
uint32_t waveOutPrepareHeader(uint32_t h,CP_AUDIO_WAVE_HEADER*p,uint32_t n){counts[1]++;if(h!=88||n!=32)abi=2;if(fail==2)return 9;p->flags|=2;return 0;}
uint32_t waveOutWrite(uint32_t h,CP_AUDIO_WAVE_HEADER*p,uint32_t n){counts[2]++;if(h!=88||n!=32)abi=3;if(synchronous){p->flags|=1;cp_audio_play_callback(h,0x3bd,&play,(uint32_t)p,0);}return fail==3?9:0;}
uint32_t waveOutUnprepareHeader(uint32_t h,CP_AUDIO_WAVE_HEADER*p,uint32_t n){counts[3]++;if(h!=88||n!=32)abi=4;if(fail==4)return 9;p->flags&=~2u;return 0;}
uint32_t waveOutReset(uint32_t h){counts[4]++;if(h!=88)abi=5;return fail==5?9:0;}
uint32_t waveOutClose(uint32_t h){counts[5]++;if(h!=88)abi=6;return fail==6?9:0;}
uint32_t Play(uint32_t op){uint32_t i,r;switch(op){
 case 0:return cp_audio_play_begin(&play,&cp_audio_ce_wave_api,&lease,epoch,device,rate,channels,now);
 case 1:return cp_audio_play_submit(&play,epoch,play_input,play_bytes,now);
 case 2:return cp_audio_play_poll(&play,now);
 case 3:if(index>=4)return 2;play.buffers[index].header.flags|=1;cp_audio_play_callback(88,0x3bd,&play,(uint32_t)&play.buffers[index].header,0);return 0;
 case 4:return cp_audio_play_close(&play);
 case 5:playmeta[0]=play.active;playmeta[1]=play.closing;playmeta[2]=play.wave;playmeta[3]=play.error;playmeta[4]=play.driver_error;playmeta[5]=abi;playmeta[6]=driver_device;playmeta[7]=play.warming;for(i=0;i<4;i++){playmeta[8+i]=play.buffers[i].phase;playmeta[12+i]=play.buffers[i].done;playmeta[16+i]=(uint32_t)play.buffers[i].data;}return 0;
 case 6:cp_audio_play_callback(99,0x3bd,&play,1,0);cp_audio_play_callback(88,0x3bd,&play,1,0);return 0;
 case 7:return sizeof play;
 case 8:r=cp_audio_output(&stream,epoch,&view,&view_bytes,&view_token,now);if(r)return r;r=cp_audio_pcm16(play_pcm,view,view_bytes);if(r)return r;r=cp_audio_play_submit(&play,epoch,play_pcm,view_bytes,now);if(r)return r;return cp_audio_consume(&stream,epoch,view_token,now);
 case 9:for(i=0;i<sizeof play;i++)if(((const uint8_t*)&play)[i])return 0;return 1;
 }return 99;}
