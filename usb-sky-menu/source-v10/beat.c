/* Ambient microphone energy/onset estimate, not direct song PCM or tempo.
 * Included after controller.c. All capture APIs are resolved from coredll.
 * Unknown OEM voice/call readiness prevents capture; no audio-route writes.
 * CALLBACK_NULL polling keeps driver-owned pointers in four static buffers.
 * Reset/stop/unprepare/close are applied only to our returned waveIn handle. */
typedef struct __attribute__((packed)){
 unsigned short tag,channels;U32 samples_per_sec,bytes_per_sec;
 unsigned short alignment,bits,extra;
} BEATFORMAT;
typedef struct BEATHDR{
 char *data;U32 size,recorded,user;volatile U32 flags;U32 loops;
 struct BEATHDR *next;U32 reserved;
} BEATHDR;
typedef U32 (*BEATOPEN)(H*,U32,const BEATFORMAT*,U32,U32,U32);
typedef U32 (*BEATHANDLE)(H);
typedef U32 (*BEATBUFFER)(H,BEATHDR*,U32);
typedef int (*BEATGET)(void);
static BEATOPEN beat_open_api;
static BEATHANDLE beat_start_api,beat_stop_api,beat_reset_api,beat_close_api;
static BEATBUFFER beat_prepare_api,beat_unprepare_api,beat_add_api;
static BEATGET beat_sound_ready,beat_voice,beat_tmu_ready,beat_call;
static H beat_handle;
static short beat_samples[4][512];
static BEATHDR beat_headers[4];
static unsigned char beat_prepared[4];
static int beat_started,beat_suspended,beat_attempted,beat_impulse;
static U32 beat_last_attempt,beat_last_update,beat_last_onset,beat_log_window;
static int beat_previous_energy,beat_noise=128,beat_onset_seen,beat_log_count;
static U32 beat_summary_at,beat_buffer_count,beat_sample_count,beat_peak,beat_onset_count;
static U32 beat_pcm_at;static int beat_stalled,beat_gate_logged;
static int beat_gate_values[4];
static W *beat_copy(W *out,const W *in){while(*in)*out++=*in++;*out=0;return out;}
static W *beat_number(W *out,int value){W tmp[12];U32 v;int n=0;
 if(value<0){*out++='-';v=0u-(U32)value;}else v=(U32)value;
 do{tmp[n++]=(W)('0'+v%10);v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static void beat_api_result(const W *operation,U32 result,int index){
 W text[160],*out=beat_copy(text,L("Mic API: operation="));out=beat_copy(out,operation);
 out=beat_copy(out,L(" result="));out=beat_number(out,(int)result);
 out=beat_copy(out,L(" buffer="));beat_number(out,index);logline(text);
}
static void beat_summary(U32 now){W text[200],*out;
 if((U32)(now-beat_summary_at)<10000)return;beat_summary_at=now;
 out=beat_copy(text,L("Mic 10s summary: buffers="));out=beat_number(out,(int)beat_buffer_count);
 out=beat_copy(out,L(" samples="));out=beat_number(out,(int)beat_sample_count);
 out=beat_copy(out,L(" peak_energy="));out=beat_number(out,(int)beat_peak);
 out=beat_copy(out,L(" onsets="));beat_number(out,(int)beat_onset_count);logline(text);
 beat_buffer_count=beat_sample_count=beat_peak=beat_onset_count=0;
}
static const W *beat_status=L("Ambient beat estimate: microphone unavailable");
static void beat_set_status(const W *status){
 if(beat_status!=status){beat_status=status;logline(status);}
}
static int beat_idle(void){
 int values[4],i,changed=!beat_gate_logged;W text[200],*out;
 values[0]=beat_sound_ready?beat_sound_ready():-1;values[1]=beat_tmu_ready?beat_tmu_ready():-1;
 values[2]=beat_voice?beat_voice():-1;values[3]=beat_call?beat_call():-1;
 for(i=0;i<4;i++)if(values[i]!=beat_gate_values[i])changed=1;
 if(changed){for(i=0;i<4;i++)beat_gate_values[i]=values[i];beat_gate_logged=1;
  out=beat_copy(text,L("Mic readiness: sound_basic="));out=beat_number(out,values[0]);
  out=beat_copy(out,L(" tmu_basic="));out=beat_number(out,values[1]);
  out=beat_copy(out,L(" voice="));out=beat_number(out,values[2]);
  out=beat_copy(out,L(" call="));beat_number(out,values[3]);logline(text);
 }
 return values[0]==1&&values[1]==1&&values[2]==0&&values[3]==0;
}
static int beat_available(void){return beat_handle&&beat_started&&!beat_suspended;}
static int beat_level(void){return beat_impulse>>6;} /* 0..16, about 256ms decay */
static const W *beat_status_text(void){return beat_status;}
static void beat_close(void){
 int i;U32 result;H own=beat_handle;
 beat_last_attempt=beat_last_update;
 beat_started=0;beat_suspended=1;beat_impulse=0;
 beat_previous_energy=0;beat_noise=128;beat_onset_seen=0;
 if(!own)return;
 result=beat_stop_api(own);if(result)beat_api_result(L("stop"),result,-1);
 result=beat_reset_api(own);if(result)beat_api_result(L("reset"),result,-1);
 for(i=0;i<4;i++)if(beat_prepared[i]){
  result=beat_unprepare_api(own,&beat_headers[i],sizeof(BEATHDR));
  if(result==0)beat_prepared[i]=0;else beat_api_result(L("unprepare"),result,i);
 }
 result=beat_close_api(own);beat_api_result(L("close"),result,-1);
 if(result==0){
  U32 j;beat_handle=0;
  for(i=0;i<4;i++){
   beat_prepared[i]=0;beat_headers[i].recorded=0;
   for(j=0;j<512;j++)beat_samples[i][j]=0;
  }
 }else beat_set_status(L("Ambient beat estimate: microphone release pending"));
 /* A failed release retains only our handle/buffers for a later retry.
  * Never open another stream while that handle is still owned. */
}
static void beat_cleanup(U32 now){
 /* Called by the OEM message observer only after the menu is closed.
  * Retained driver buffers must outlive failed release. This path releases
  * only our stopped stream; it never queries, opens, starts or requeues. */
 if(beat_handle&&!beat_started&&(U32)(now-beat_last_attempt)>=5000){
  beat_close();beat_last_attempt=now;
 }
}
static void beat_init(void){
 H core=GetModuleHandleW(L("coredll.dll"));
 H sound=GetModuleHandleW(L("LibSound.dll")),tmu=GetModuleHandleW(L("LibTMU.dll"));
 logline(L("Microphone rhythm enabled by default; capture requires idle OEM voice / call."));
 beat_open_api=(BEATOPEN)oemexport(core,L("waveInOpen"));
 beat_start_api=(BEATHANDLE)oemexport(core,L("waveInStart"));
 beat_stop_api=(BEATHANDLE)oemexport(core,L("waveInStop"));
 beat_reset_api=(BEATHANDLE)oemexport(core,L("waveInReset"));
 beat_close_api=(BEATHANDLE)oemexport(core,L("waveInClose"));
 beat_prepare_api=(BEATBUFFER)oemexport(core,L("waveInPrepareHeader"));
 beat_unprepare_api=(BEATBUFFER)oemexport(core,L("waveInUnprepareHeader"));
 beat_add_api=(BEATBUFFER)oemexport(core,L("waveInAddBuffer"));
 beat_sound_ready=(BEATGET)oemexport(sound,L("lSoundGetBasicStatusReceived"));
 beat_voice=(BEATGET)oemexport(sound,L("lSoundGetVUIStatus"));
 beat_tmu_ready=(BEATGET)oemexport(tmu,L("lTMUGetReceiveBasicStatus"));
 beat_call=(BEATGET)oemexport(tmu,L("ITMUGetIsBTCall"));
 beat_attempted=0;beat_last_update=0;beat_impulse=0;
 beat_previous_energy=0;beat_noise=128;beat_onset_seen=0;
 beat_log_count=0;beat_log_window=0;
 beat_summary_at=beat_last_update;beat_buffer_count=beat_sample_count=beat_peak=beat_onset_count=0;
 beat_pcm_at=0;beat_stalled=beat_gate_logged=0;
 logline(L("Mic capture format: PCM mono 16000Hz 16-bit; no samples saved; summaries every 10s."));
 if(!beat_open_api||!beat_start_api||!beat_stop_api||!beat_reset_api||
    !beat_close_api||!beat_prepare_api||!beat_unprepare_api||!beat_add_api)
  beat_set_status(L("Ambient beat estimate: capture API unavailable"));
 else if(!beat_idle())beat_set_status(L("Ambient beat estimate: waiting for idle voice / call"));
 else beat_set_status(L("Ambient beat estimate: microphone pending"));
}
static int beat_open_capture(U32 now){
 static const BEATFORMAT format __attribute__((aligned(4)))={1,1,16000,32000,2,16,0};
 H queried=0;int i;U32 result;
 beat_attempted=1;beat_last_attempt=now;
 if(!beat_open_api||!beat_start_api||!beat_stop_api||!beat_reset_api||
    !beat_close_api||!beat_prepare_api||!beat_unprepare_api||!beat_add_api)return 0;
 /* WAVE_FORMAT_QUERY=1, WAVE_MAPPER=-1. Query does not start capture. */
 result=beat_open_api(&queried,0xffffffffu,&format,0,0,1);
 beat_api_result(L("format_query"),result,-1);
 if(result){beat_set_status(result==4?
  L("Ambient beat estimate: microphone owned by another app"):
  L("Ambient beat estimate: microphone format unavailable"));return 0;}
 result=beat_open_api(&beat_handle,0xffffffffu,&format,0,0,0);
 beat_api_result(L("open"),result,-1);
 if(result||!beat_handle){
  beat_handle=0;beat_set_status(result==4?
   L("Ambient beat estimate: microphone owned by another app"):
   L("Ambient beat estimate: microphone unavailable"));return 0;
 }
 beat_suspended=0;
 for(i=0;i<4;i++){
  BEATHDR *h=&beat_headers[i];
  h->data=(char*)beat_samples[i];h->size=sizeof(beat_samples[i]);h->recorded=0;
  h->user=0;h->flags=0;h->loops=0;h->next=0;h->reserved=0;
  result=beat_prepare_api(beat_handle,h,sizeof(BEATHDR));
  if(result){beat_api_result(L("prepare"),result,i);beat_close();goto failure;}
  beat_prepared[i]=1;
  result=beat_add_api(beat_handle,h,sizeof(BEATHDR));
  if(result){beat_api_result(L("initial_add"),result,i);beat_close();goto failure;}
 }
 result=beat_start_api(beat_handle);beat_api_result(L("start"),result,-1);
 if(result){beat_close();goto failure;}
 beat_pcm_at=now;beat_stalled=0;
 beat_started=1;beat_set_status(L("Ambient microphone beat estimate (not direct music PCM)"));return 1;
failure:
 if(!beat_handle)beat_set_status(L("Ambient beat estimate: capture start failed"));return 0;
}
static void beat_analyze(const short *samples,U32 count,U32 now){
 U32 i,sum=0;int average=0,energy;
 if(!count||count>512)return;
 for(i=0;i<count;i++)average+=samples[i];average/=(int)count;
 for(i=0;i<count;i++){int sample=(int)samples[i]-average;sum+=(U32)(sample<0?-sample:sample);}
 energy=(int)(sum/count);
 beat_buffer_count++;beat_sample_count+=count;if((U32)energy>beat_peak)beat_peak=(U32)energy;
 if(energy>500&&energy>beat_noise+beat_noise/2+200&&
    energy>beat_previous_energy+beat_previous_energy/4+100&&
    (!beat_onset_seen||(U32)(now-beat_last_onset)>=180)){
  beat_impulse=1024;beat_last_onset=now;beat_onset_seen=1;
  beat_onset_count++;
  if((U32)(now-beat_log_window)>=10000){beat_log_window=now;beat_log_count=0;}
  if(beat_log_count<4){logline(L("Ambient beat estimate: energy onset detected"));beat_log_count++;}
 }
 beat_noise+=(energy-beat_noise)/16;beat_previous_energy=energy;
}
static void beat_update(U32 now){
 U32 elapsed=now-beat_last_update,result;int i;
 beat_last_update=now;
 if(!beat_summary_at)beat_summary_at=now;beat_summary(now);
 if(elapsed>256)beat_impulse=0;
 else if(beat_impulse>(int)(elapsed*4))beat_impulse-=(int)(elapsed*4);
 else beat_impulse=0;
 if(!beat_idle()){
  if(beat_handle&&(beat_started||(U32)(now-beat_last_attempt)>=5000)){
   beat_last_attempt=now;beat_close();
  }
  beat_set_status(L("Ambient beat estimate: waiting for idle voice / call"));return;
 }
 if(beat_handle&&!beat_started){
  if((U32)(now-beat_last_attempt)>=5000){beat_last_attempt=now;beat_close();}
  return;
 }
 if(!beat_handle){
  if(beat_attempted&&(U32)(now-beat_last_attempt)<5000)return;
  beat_open_capture(now);return;
 }
 for(i=0;i<4;i++){
  BEATHDR *h=&beat_headers[i];
  if(!(h->flags&1))continue; /* WHDR_DONE */
  if(h->recorded>h->size||(h->recorded&1)){
   beat_close();beat_set_status(L("Ambient beat estimate: invalid capture buffer"));return;
  }
  if(h->recorded){beat_pcm_at=now;beat_stalled=0;}
  beat_analyze(beat_samples[i],h->recorded/2,now);
  h->recorded=0;
  result=beat_add_api(beat_handle,h,sizeof(BEATHDR));if(result){
   beat_api_result(L("requeue"),result,i);
   beat_close();beat_set_status(L("Ambient beat estimate: capture buffer unavailable"));return;
  }
 }
 if(!beat_stalled&&(U32)(now-beat_pcm_at)>=3000){
  beat_stalled=1;logline(L("Mic capture stalled: no nonempty PCM buffer for at least 3s."));
 }
}
