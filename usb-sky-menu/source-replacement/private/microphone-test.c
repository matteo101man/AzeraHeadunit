/* Emulator-only ADC -> original wave driver -> real PCM gain/meter probe.
 * Saves numerical levels and ownership results, never recorded PCM. */
#include "../runtime/pcm-in-ce.c"
#include "../runtime/microphone.c"
#include "../runtime/owners.c"
typedef void*H;typedef unsigned short W;
#define L(s) ((const W*)L##s)
extern H CreateMutexW(void*,int,const W*);
extern int ReleaseMutex(H);
extern GM_U32 WaitForSingleObject(H,GM_U32);
extern GM_U32 GetLastError(void);
extern GM_U32 GetTickCount(void);
extern void Sleep(GM_U32);
extern GM_U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,GM_U32,GM_U32,void*,GM_U32,GM_U32,H);
extern int WriteFile(H,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern void ExitThread(GM_U32);
static GM_PCM_IN input;static GM_MICROPHONE mic;static GM_MIC_METER meter;
static GM_U32 report[20]={0x4d475a41u,1},gains[3]={64,256,1024};
static volatile GM_U32 captured[GM_INPUT_SLOTS],stamped[GM_INPUT_SLOTS];
static void capture_callback(GM_U32 wave,GM_U32 message,void*context,GM_U32 header,GM_U32 unused){GM_U32 k;
 /* Publish the local capture tick before gm_input_callback publishes done.
  * The callback and its storage survive reset/close just like the ring owner. */
 if(context==&input&&wave&&wave==input.wave&&message==0x3c0&&(input.phase==GM_INPUT_STARTING||input.phase==GM_INPUT_RUNNING))
  for(k=0;k<GM_INPUT_SLOTS;k++){GM_INPUT_BUFFER*b=&input.buffers[k];if(header==(GM_U32)&b->header&&(b->header.flags&1)&&(b->phase==GM_INPUT_SUBMITTING||b->phase==GM_INPUT_QUEUED)){captured[k]=GetTickCount();stamped[k]=1;break;}}
 gm_input_callback(wave,message,context,header,unused);
}
static GM_U32 capture_open(GM_U32*h,GM_U32 d,const GM_PCM_FORMAT*f,void*cb,void*ctx){
 if(cb!=(void*)gm_input_callback||ctx!=&input)return 13;
 return gm_input_ce_open(h,d,f,(void*)capture_callback,ctx);
}
static void finish(void){GM_U32 written=0;H f=CreateFileW(L("\\DiskB\\microphone-result.bin"),0x40000000u,0,0,2,0x80,0);
 if(f!=(H)0xffffffffu){WriteFile(f,report,sizeof report,&written,0);FlushFileBuffers(f);CloseHandle(f);}
 f=CreateFileW(L("\\DiskB\\microphone-complete.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(H)0xffffffffu){static const W done[]=L"\xfeffmicrophone probe complete";WriteFile(f,done,sizeof done-2,&written,0);FlushFileBuffers(f);CloseHandle(f);}
}
void CollectorEntry(void){H owner=0,voice=0;GM_U32 i,start,n,sequence=0,result,local,rawpeak=0,j,now,tick,k;const void*data=0;GM_INPUT_API api;
 if(GetFileAttributesW(L("\\DiskB\\GM-MICROPHONE-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 report[3]=1;owner=CreateMutexW(0,0,L("GMarketReplacement-v1-microphone"));
 if(!owner||WaitForSingleObject(owner,0)!=0)goto failed;
 report[3]=2;voice=CreateMutexW(0,0,L("Voice_Handler"));if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto failed;
 gm_input_init(&input);gm_mic_init(&mic);api=gm_input_ce_api;api.open=capture_open;
 for(i=0;i<3;i++){
  report[3]=3;if(gm_mic_activate(&mic,GM_MIC_CAR,i+1)!=GM_OK||gm_mic_gain(&mic,gains[i])!=GM_OK)goto failed;
  for(k=0;k<GM_INPUT_SLOTS;k++)stamped[k]=captured[k]=0;
  if(gm_input_open(&input,&api,i+1,16000,GetTickCount())!=GM_OK)goto failed;
  report[3]=4;if(gm_input_start(&input,i+1,GetTickCount())!=GM_OK)goto failed;
  local=0;sequence=0;start=GetTickCount();
  while(local<8&&GetTickCount()-start<6500){
   report[3]=5;now=GetTickCount();result=gm_input_poll(&input,now);if(result!=GM_OK)goto failed;
   if(!gm_input_has(&input)){Sleep(10);continue;}
   report[3]=6;n=0;data=0;if(gm_input_get(&input,&data,&n,now)!=GM_OK||!data||!n||n>1100)goto failed;
   tick=0;for(k=0;k<GM_INPUT_SLOTS;k++)if(data==input.buffers[k].bytes&&stamped[k]){tick=captured[k];break;}if(k==GM_INPUT_SLOTS)goto failed;now=GetTickCount();
   rawpeak=0;for(j=0;j<n;j++){const GM_U8*p=(const GM_U8*)data+j*2;GM_U32 raw=p[0]|((GM_U32)p[1]<<8);int v=raw&0x8000u?(int)raw-65536:(int)raw;GM_U32 mag=v<0?(GM_U32)-v:(GM_U32)v;if(mag>rawpeak)rawpeak=mag;}
   if(rawpeak){
    report[3]=7;
    if(gm_mic_process(&mic,GM_MIC_CAR,i+1,++sequence,(GM_U8*)data,n,tick,now)!=GM_OK||gm_mic_meter(&mic,now,&meter)!=GM_OK)goto failed;
    if(!meter.valid||meter.raw_peak!=rawpeak||meter.gain!=gains[i]||!meter.peak||meter.samples!=n||meter.source!=GM_MIC_CAR)goto failed;
    if(i==0&&meter.peak!=rawpeak/4)goto failed;
    if(i==1&&meter.peak!=rawpeak)goto failed;
    if(i==2&&meter.peak<rawpeak)goto failed;
    if(rawpeak>report[7])report[7]=rawpeak;
    if(meter.peak>report[8+i])report[8+i]=meter.peak;
    if(i==2)report[11]+=meter.clipped;
    local++;report[5]++;report[6]+=n;
   }
   report[3]=8;if(gm_input_return(&input,data)!=GM_OK)goto failed;report[12]++;data=0;
  }
  if(local!=8)goto failed;
  report[16]=gm_mic_meter(&mic,tick+251,&meter)==GM_UNAVAILABLE&&!meter.valid&&!meter.peak;
  report[3]=9;gm_input_revoke(&input);if(gm_input_close(&input)!=GM_OK)goto failed;
  gm_mic_stop(&mic);report[17]=gm_mic_meter(&mic,now,&meter)==GM_UNAVAILABLE&&!meter.valid&&!meter.peak;
  report[18]=gm_mic_process(&mic,GM_MIC_CAR,i+1,sequence+1,input.buffers[0].bytes,1,now,now)==GM_REJECTED;
  report[13]++;
 }
 report[14]=input.wave==0;report[15]=input.phase;report[3]=0;
 report[2]=report[5]==24&&report[13]==3&&report[14]&&report[16]&&report[17]&&report[18]&&report[7]>0;
 finish();CloseHandle(voice);ReleaseMutex(owner);CloseHandle(owner);ExitThread(report[2]?0:8);return;
failed:
 report[4]=input.error;report[19]=gm_input_close(&input);report[15]=input.phase;finish();
 if(voice)CloseHandle(voice);if(owner){ReleaseMutex(owner);CloseHandle(owner);}ExitThread(8);
}
