#include "../audio-jitter.c"
#include "../audio-playback.c"
#include "../audio-paced-playback.c"
static CP_AUDIO_JITTER test;static CP_AUDIO_PACED paced;static uint8_t in[640],out[8192];
static uint32_t lease=1,checks,writes,resets,closes,nonzero_writes;static CP_AUDIO_PLAYBACK*owner;
void cp_crypto_wipe(void*p,uint32_t n){uint32_t i;volatile uint8_t*b=p;for(i=0;i<n;i++)b[i]=0;}
static uint32_t wo(uint32_t*w,uint32_t d,const CP_AUDIO_WAVE_FORMAT*f,void*cb,void*u){(void)d;(void)f;(void)cb;*w=7;owner=u;return 0;}
static uint32_t wp(uint32_t w,CP_AUDIO_WAVE_HEADER*h){(void)w;h->flags=2;return 0;}
static uint32_t ww(uint32_t w,CP_AUDIO_WAVE_HEADER*h){uint32_t i,nonzero=0;writes++;for(i=0;i<h->bytes;i++)nonzero|=h->data[i];nonzero_writes+=!!nonzero;h->flags|=1;cp_audio_play_callback(w,0x3bd,owner,(uint32_t)(uintptr_t)h,0);return 0;}
static uint32_t wu(uint32_t w,CP_AUDIO_WAVE_HEADER*h){(void)w;h->flags=0;return 0;}
static uint32_t wr(uint32_t w){(void)w;resets++;return 0;}
static uint32_t wc(uint32_t w){(void)w;closes++;return 0;}
static CP_AUDIO_WAVE_API api={wo,wp,ww,wu,wr,wc};
#define CHECK(x) do { checks++; if(!(x))return checks; }while(0)
uint32_t Run(void){uint32_t i,n,sample;int32_t delay;
 CHECK(cp_jitter_begin(&test,4,16000,1,320,40)==0);
 for(i=0;i<640;i++)in[i]=0x11;CHECK(cp_jitter_push(&test,4,1000,in,640,1000)==0);
 for(i=0;i<640;i++)in[i]=0x33;CHECK(cp_jitter_push(&test,4,1640,in,640,1005)==0);
 for(i=0;i<640;i++)in[i]=0x22;CHECK(cp_jitter_push(&test,4,1320,in,640,1010)==0);
 CHECK(cp_jitter_push(&test,4,1320,in,640,1010)==8);
 CHECK(cp_jitter_pop(&test,4,out,sizeof out,&n,&sample,1039)==1&&n==0);
 for(i=0;i<3;i++){CHECK(cp_jitter_pop(&test,4,out,sizeof out,&n,&sample,1040+i*20)==0&&n==640&&sample==1000+i*320);CHECK(out[0]==0x11*(i+1)&&out[639]==out[0]);}
 CHECK(cp_jitter_push(&test,4,1000,in,640,1080)==3);
 CHECK(cp_jitter_pop(&test,4,out,sizeof out,&n,&sample,1100)==0&&test.underruns==1);for(i=0;i<n;i++)CHECK(out[i]==0);
 CHECK(cp_jitter_push(&test,4,1000+320*20,in,640,1100)==6);
 CHECK(cp_jitter_pop(&test,4,out,sizeof out,&n,&sample,2000)==3&&!test.active);
 for(i=0;i<sizeof test;i++)CHECK(((uint8_t*)&test)[i]==0);
 CHECK(cp_jitter_begin(&test,5,16000,1,320,40)==0);CHECK(cp_jitter_push(&test,5,0xffffff00u,in,640,0xfffffff0u)==0);
 CHECK(cp_jitter_pop(&test,5,out,sizeof out,&n,&sample,0x17)==1);CHECK(cp_jitter_pop(&test,5,out,sizeof out,&n,&sample,0x18)==0&&sample==0xffffff00u);
 CHECK(cp_jitter_push(&test,5,0x40,in,640,0x19)==0);CHECK(cp_jitter_pop(&test,5,out,sizeof out,&n,&sample,0x2c)==0&&sample==0x40);
 cp_jitter_stop(&test);CHECK(cp_audio_paced_begin(&paced,&api,&lease,9,1,16000,1,320,40,1000)==0);
 CHECK(cp_audio_paced_push(&paced,9,1000,in,640,1000)==1);CHECK(cp_audio_paced_step(&paced,1000)==1&&writes==4&&!paced.playback.warming);
 CHECK(cp_audio_paced_push(&paced,9,1000,in,640,1000)==0);CHECK(cp_audio_paced_video_delay(&paced,9,1320,1010,&delay)==0&&delay==50);
 CHECK(cp_audio_paced_step(&paced,1039)==1&&nonzero_writes==0);CHECK(cp_audio_paced_step(&paced,1040)==0&&nonzero_writes==1&&paced.submitted==1);
 CHECK(cp_audio_paced_push(&paced,9,1320,in,640,1041)==0);lease=2;CHECK(cp_audio_paced_step(&paced,1042)==3&&!paced.active&&!paced.jitter.active&&!paced.playback.active&&resets&&closes);
 for(i=0;i<sizeof paced.pcm;i++)CHECK(!paced.pcm[i]);CHECK(cp_audio_paced_video_delay(&paced,9,1320,1042,&delay)==3);return 0;
}
uint32_t Count(void){return checks;}
