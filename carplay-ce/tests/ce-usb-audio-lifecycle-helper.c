/* Private emulator only: explicit local lab grant, real native audio API. */
static CP_AUDIO_RECEIVER usb_audio_receiver;
static CP_AUDIO_SESSION usb_audio_session;
static uint8_t usb_audio_plain[CP_AUDIO_UDP_PCM];
static H usb_audio_owner,usb_audio_voice;
static U32 usb_audio_record[32],usb_audio_written;
static void usb_audio_path(W*out,const W*prefix,U32 packet){W digits[12];U32 n=0;while(*prefix)*out++=*prefix++;*out++=(W)('0'+epoch);if(packet){*out++='-';do{digits[n++]=(W)('0'+packet%10);packet/=10;}while(packet);while(n)*out++=digits[--n];}*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static U32 usb_audio_pending(void){U32 i,n=0;for(i=0;i<4;i++){CP_AUDIO_PLAY_BUFFER*b=&usb_audio_receiver.playback.buffers[i];if(b->phase==3&&!b->done&&!(b->header.flags&1))n++;}return n;}
static U32 usb_audio_lifecycle_request(CP_BP_VIEW*parser,const uint8_t*p,const CP_EVENT_MESSAGE_VIEW*v){U32 before=cp_audio_resource_allowed(&usb_media_resources.audio),pending=usb_audio_pending(),r;W path[100];
 r=cp_media_resources_request(&usb_media_resources,parser,p,v);
 if(r==200&&before&&!cp_audio_resource_allowed(&usb_media_resources.audio)&&epoch<3){usb_audio_record[21]=pending;usb_audio_record[22]=cp_screen_resource_allowed(&screen_resource);usb_audio_record[23]=cp_session_setup_recorded(&session);usb_audio_record[24]=usb_audio_factory_lease==epoch;usb_audio_path(path,L("\\DiskB\\usb-audio-loss-observed-"),0);if(!write(path,p,v->bytes))return 500;}
 return r;
}
static void usb_audio_lifecycle_before_stop(void){usb_audio_record[25]=usb_audio_pending();usb_audio_record[27]=usb_audio_session.audio.received;usb_audio_record[28]=usb_audio_session.audio.dropped;usb_audio_record[29]=!!usb_audio_gate.output_lease;}
static void usb_audio_callback(U32 wave,U32 message,void*user,U32 header,U32 unused){if(message==0x3bd){usb_audio_record[8]++;if(!usb_audio_record[20])usb_audio_record[20]=GetTickCount()-usb_audio_receiver.playback.warm_at;}cp_audio_play_callback(wave,message,user,header,unused);}
static U32 usb_audio_wave_open(U32*h,U32 device,const CP_AUDIO_WAVE_FORMAT*f,void*callback,void*user){(void)callback;usb_audio_record[5]++;return cp_audio_ce_wave_api.open(h,device,f,(void*)usb_audio_callback,user);}
static U32 usb_audio_wave_write(U32 wave,CP_AUDIO_WAVE_HEADER*header){U32 r,j;W path[100];
 if(!usb_audio_receiver.playback.warming){
  if(header->bytes!=1408)return 13;
  for(j=0;j<704;j++){uint16_t expected=(uint16_t)((int)((j+usb_audio_written*7)%129)-64);if(header->data[j*2]!=(uint8_t)expected||header->data[j*2+1]!=(uint8_t)(expected>>8)){usb_audio_record[11]=1;return 13;}}
 }
 r=cp_audio_ce_wave_api.write(wave,header);if(r)return r;
 if(usb_audio_receiver.playback.warming)usb_audio_record[6]++;
 else{usb_audio_written++;usb_audio_path(path,L("\\DiskB\\usb-audio-written-"),usb_audio_written);if(!write(path,header->data,header->bytes))return 13;usb_audio_record[7]++;}
 return 0;
}
static const CP_AUDIO_WAVE_API usb_audio_wave={usb_audio_wave_open,play_ce_prepare,usb_audio_wave_write,play_ce_unprepare,waveOutReset,waveOutClose};
static int usb_audio_idle_pump(void){U32 r,now=GetTickCount(),gap;W path[100];
 if(usb_audio_record[2]!=epoch){fixture_zero(usb_audio_record,sizeof usb_audio_record);usb_audio_written=0;usb_audio_record[0]=0x4c415a41;usb_audio_record[1]=1;usb_audio_record[2]=epoch;}
 if(!usb_audio_factory_lease){usb_audio_path(path,L("\\DiskB\\usb-audio-grant-request-"),0);if(GetFileAttributesW(path)!=0xffffffffu){
  if(!usb_audio_gate.active||!cp_audio_resource_allowed(&usb_media_resources.audio)||!gm_factory_owners_absent())return 0;
  usb_audio_owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));if(!usb_audio_owner||WaitForSingleObject(usb_audio_owner,0)!=0)return 0;
  usb_audio_voice=CreateMutexW(0,0,L("Voice_Handler"));if(!usb_audio_voice||GetLastError()==183)return 0;
  usb_audio_factory_lease=epoch;usb_audio_record[3]=1;usb_audio_path(path,L("\\DiskB\\usb-audio-authority-"),0);if(!write(path,&epoch,4))return 0;
 }}
 if(usb_audio_gate.active){r=cp_audio_resource_gate_step(&usb_audio_gate);if(r!=CP_AUDIO_OK&&r!=CP_AUDIO_WAIT&&r!=CP_AUDIO_STALE)return 0;}
 if(usb_audio_input_lease)return 0;
 if(usb_audio_receiver.playback.active){gap=now-usb_audio_record[17];if(usb_audio_record[17]&&gap>usb_audio_record[16])usb_audio_record[16]=gap;usb_audio_record[17]=now;usb_audio_record[14]=usb_audio_receiver.playback.warming;usb_audio_record[15]=now-usb_audio_receiver.playback.warm_at;}
 r=cp_audio_receiver_step(&usb_audio_receiver,GetTickCount());
 if(epoch<3&&usb_audio_record[21]&&!usb_audio_record[26]&&!usb_audio_receiver.playback.active&&!usb_audio_session.audio.active){
  usb_audio_record[26]=!usb_audio_gate.output_lease&&cp_screen_resource_allowed(&screen_resource)&&cp_session_setup_recorded(&session)&&session.screen.started&&session.screen.stream.active&&usb_audio_receiver.control&&usb_audio_receiver.control->active&&usb_audio_factory_lease==epoch;
  if(usb_audio_record[26])save_cycle(L("\\DiskB\\usb-audio-loss-retired-"),usb_audio_record);
 }
 if(epoch==3&&usb_audio_receiver.submitted==16&&!usb_audio_record[21]){usb_audio_record[21]=usb_audio_pending();if(usb_audio_record[21]){usb_audio_record[22]=cp_screen_resource_allowed(&screen_resource);usb_audio_record[23]=cp_session_setup_recorded(&session);usb_audio_record[24]=usb_audio_factory_lease==epoch;usb_audio_record[26]=usb_audio_receiver.playback.active&&usb_audio_session.audio.active;save_cycle(L("\\DiskB\\usb-audio-queued-"),usb_audio_record);}}
 return r==CP_CHANNEL_OK||r==CP_CHANNEL_WAIT||r==CP_CHANNEL_CLOSED;
}
static void usb_audio_idle_after_stop(void){U32 r,at=GetTickCount();
 cp_audio_receiver_stop(&usb_audio_receiver);do{r=cp_audio_receiver_step(&usb_audio_receiver,GetTickCount());if(r==CP_CHANNEL_CLOSED)break;Sleep(2);}while(GetTickCount()-at<2000);
 usb_audio_record[4]=r==CP_CHANNEL_CLOSED&&!usb_audio_receiver.playback.active&&!usb_audio_session.audio.active&&!usb_audio_session.audio.owned&&!usb_audio_session.closing;
 usb_audio_record[9]=usb_audio_receiver.submitted;usb_audio_record[10]=usb_audio_receiver.error;
 while(r!=CP_CHANNEL_CLOSED){Sleep(10);r=cp_audio_receiver_step(&usb_audio_receiver,GetTickCount());}usb_audio_factory_lease=0;if(usb_audio_voice){CloseHandle(usb_audio_voice);usb_audio_voice=0;}if(usb_audio_owner){ReleaseMutex(usb_audio_owner);CloseHandle(usb_audio_owner);usb_audio_owner=0;}
 usb_audio_record[12]=!usb_audio_gate.output_lease&&!usb_audio_input_lease;usb_audio_record[13]=store_erased(usb_audio_plain,sizeof usb_audio_plain);
 save_cycle(L("\\DiskB\\usb-audio-lifecycle-"),usb_audio_record);
}
