#include "audio-ip6-arm.c"
#include "../microphone-uplink.c"
#include "../../usb-sky-menu/source-replacement/runtime/microphone.c"
#include "../../usb-sky-menu/source-replacement/runtime/pcm-in.c"
#include "../native-microphone.c"
static CP_MIC_UPLINK mic;
uint32_t mic_source=1,mic_epoch=10,mic_gain=256,mic_sequence=1,mic_captured=1000;
uint32_t mic_meta[16];
static CP_NATIVE_MIC native;static GM_PCM_HEADER*ih[8];static uint32_t icount,framebase;static void(*icb)(uint32_t,uint32_t,void*,uint32_t,uint32_t);static void*ictx;
static uint32_t itick(void){return now;}
static uint32_t iopen(uint32_t*h,uint32_t d,const GM_PCM_FORMAT*f,void*cb,void*ctx){(void)d;if(f->rate!=16000)return 1;*h=33;icb=cb;ictx=ctx;return 0;}
static uint32_t iprepare(uint32_t h,GM_PCM_HEADER*p){(void)h;p->flags|=2;return 0;}
static uint32_t iadd(uint32_t h,GM_PCM_HEADER*p){uint32_t i;(void)h;for(i=0;i<icount;i++)if(ih[i]==p)return 0;if(icount==8)return 1;ih[icount++]=p;return 0;}
static uint32_t istart(uint32_t h){(void)h;return 0;}
static uint32_t ireset(uint32_t h){uint32_t i;(void)h;for(i=0;i<icount;i++)ih[i]->flags|=1;return 0;}
static uint32_t iunprepare(uint32_t h,GM_PCM_HEADER*p){(void)h;p->flags=0;return 0;}
static uint32_t iclose(uint32_t h){(void)h;return 0;}
static GM_INPUT_API input_api={iopen,iprepare,iadd,istart,ireset,iunprepare,iclose};
uint32_t Native(uint32_t op){uint32_t i,sample,index;switch(op){
 case 0:icount=framebase=0;return cp_native_mic_begin(&native,&mic,&input_api,itick);
 case 1:if(!icount)return 2;index=(framebase/1100)%icount;for(i=0;i<1100;i++){sample=framebase+i;ih[index]->data[i*2]=(uint8_t)sample;ih[index]->data[i*2+1]=(uint8_t)(sample>>8);}framebase+=1100;ih[index]->recorded=2200;ih[index]->flags|=1;icb(33,0x3c0,ictx,(uint32_t)(uintptr_t)ih[index],0);return cp_native_mic_step(&native,now);
 case 2:return cp_native_mic_close(&native);
 case 3:mic_meta[10]=native.packets;mic_meta[11]=native.used;mic_meta[12]=native.active;mic_meta[13]=native.capture.wave;return 0;
 default:return 2;}}
uint32_t Mic(uint32_t op){uint32_t i;GM_MIC_METER m;switch(op){
 case 0:return cp_mic_uplink_begin(&mic,&owner,mic_source,mic_epoch,mic_gain);
 case 1:return cp_mic_uplink_submit(&mic,mic_source,mic_epoch,mic_sequence,payload,samples,mic_captured,now);
 case 2:cp_mic_uplink_stop(&mic);return 0;
 case 3:gm_mic_meter(&mic.dsp,now,&m);mic_meta[0]=mic.active;mic_meta[1]=mic.accepted;mic_meta[2]=mic.failed;mic_meta[3]=m.valid;mic_meta[4]=m.peak;mic_meta[5]=m.raw_peak;mic_meta[6]=m.clipped;mic_meta[7]=m.sequence;mic_meta[8]=mic.dsp.epoch;mic_meta[9]=1;for(i=0;i<sizeof mic.pcm;i++)if(mic.pcm[i]||mic.wire[i])mic_meta[9]=0;return 0;
 default:return 2;}}
