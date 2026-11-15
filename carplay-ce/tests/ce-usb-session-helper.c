/* Real composite session; synchronous lab screen/event file consumers only. */
static CP_SESSION_SETUP session;
static uint8_t screen_body[1048576],screen_plain[1048576];static U32 screen_record[32],screen_ready,session_record[32],event_ready,timing_ready;static CP_RTSP_BUILD event_reply;
static uint64_t session_ntp(void*u,U32 now){(void)u;(void)now;return ((uint64_t)(3890000000u+epoch*100))<<32;}
static void screen_name(W*out,const W*prefix,U32 picture){while(*prefix)*out++=*prefix++;*out++=(W)('0'+epoch);if(picture){*out++='-';*out++=(W)('0'+picture);}*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static U32 event_erased(void){U32 i;const uint8_t*p=(const uint8_t*)&session.event.cipher,*t=(const uint8_t*)&session.event.cipher.next_token;for(i=0;i<sizeof session.event.cipher;i++)if(!(p+i>=t&&p+i<t+4)&&p[i])return 0;return !session.event.active&&!session.event.opened&&!session.event.owned&&!session.event.closing&&!session.event.control&&!session.event.config.lease&&store_erased(session.event.read_key,32)&&store_erased(session.event.write_key,32)&&store_erased(session.event.rx,sizeof session.event.rx);}
static int screen_pump(void){U32 r,n,t;const uint8_t*p;W path[100];
 if(session.bound||session.closing){if(session.committed)session_record[4]=1;if(session.screen.committed)screen_record[4]=1;r=cp_session_setup_step(&session,GetTickCount());if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT&&r!=CP_CHANNEL_CLOSED){session_record[25]=r;return 0;}
  if(session.timing.clock.synced){session_record[5]=1;if(!timing_ready){screen_name(path,L("\\DiskB\\usb-session-synced-"),0);if(!write(path,&epoch,4))return 0;timing_ready=1;}}
  if(session.event.active&&session.event.cipher.rx_ready){r=cp_event_ip6_plain(&session.event,&p,&n,&t,GetTickCount());if(r)return 0;
   if(epoch==3&&session_record[6]==2){session_record[7]=1;session_record[13]=n;if(!event_ready){screen_name(path,L("\\DiskB\\usb-event-held-"),0);if(!write(path,&t,4))return 0;event_ready=1;}}
   else{if(session_record[6]>=2)return 0;if(cp_rtsp_response(&event_reply,p,n,200,0,0,0,0))return 0;r=cp_event_ip6_send(&session.event,event_reply.data,event_reply.bytes,GetTickCount());if(r!=CP_EVENT_OK&&r!=CP_EVENT_WAIT)return 0;
    if(!r){session_record[6]++;screen_name(path,L("\\DiskB\\usb-event-"),session_record[6]);if(!write(path,p,n)||cp_event_ip6_consume(&session.event,t,GetTickCount()))return 0;cp_crypto_wipe(&event_reply,sizeof event_reply);}}
  }
  if(session.screen.error==CP_SCREEN_CLOSED)screen_record[9]=1;
  if(session.screen.stream.protocol.ready){if(cp_screen_setup_output(&session.screen,&p,&n,&t,GetTickCount()))return 0;
   if(session.screen.stream.protocol.kind==CP_SCREEN_CONFIG){if(session.screen.stream.protocol.codec!=CP_SCREEN_H264||session.screen.stream.protocol.authenticated)return 0;screen_name(path,L("\\DiskB\\usb-screen-config-"),0);if(!write(path,p,n))return 0;screen_record[6]++;}
   else{if(!session.screen.stream.protocol.authenticated)return 0;if(epoch==3&&screen_record[5]==6){screen_record[10]=1;screen_record[22]=n;screen_name(path,L("\\DiskB\\usb-screen-held-"),0);if(!screen_ready){if(!write(path,&t,4))return 0;screen_ready=1;}return 1;}if(screen_record[5]>=6)return 0;screen_record[5]++;screen_record[8]+=n;screen_name(path,L("\\DiskB\\usb-screen-frame-"),screen_record[5]);if(!write(path,p,n))return 0;}
   if(cp_screen_setup_consume(&session.screen,t,GetTickCount()))return 0;
  }
 }return 1;
}
static void screen_before_stop(void){screen_record[7]=(U32)session.screen.stream.received;screen_record[11]=session.screen.prepared;screen_record[12]=session.screen.started;screen_record[13]=session.screen.stream.protocol.ready;screen_record[14]=rtsp.active;screen_record[15]=session.screen.stream.protocol.active;screen_record[25]=session.screen.stream.protocol.counter;
 session_record[8]=session.event.received;session_record[9]=session.event.sent;session_record[10]=session.event.records;session_record[11]=session.timing.received;session_record[12]=session.timing.sent;session_record[14]=session.committed;session_record[15]=session.event.cipher.rx_ready;session_record[16]=session.event.active;session_record[17]=session.timing.active;session_record[18]=session.screen.stream.protocol.ready;session_record[28]=(U32)session.event.cipher.read_counter;session_record[29]=session.timing.clock.synced;
}
static void screen_after_stop(void){U32 i;cp_session_setup_stop(&session);for(i=0;session.closing&&i<100;i++){cp_session_setup_step(&session,GetTickCount());Sleep(2);}
 screen_record[16]=!session.screen.bound&&!session.screen.opened&&!session.screen.prepared&&!session.screen.closing&&!session.screen.control&&!session.screen.config.lease;screen_record[17]=store_erased(screen_body,sizeof screen_body)&&store_erased(screen_plain,sizeof screen_plain)&&store_erased(session.screen.key,32)&&store_erased(session.screen.stream.protocol.key,32);screen_record[18]=!session.screen.stream.active&&!session.screen.stream.owned&&!session.screen.stream.lease;screen_record[19]=secure_retired();screen_record[24]=!session.screen.opened;
 session_record[19]=!session.bound&&!session.closing&&!session.control&&!session.config.screen.lease&&!session.config.ntp&&!session.config.clock_user;session_record[20]=event_erased();session_record[21]=!session.timing.active&&!session.timing.owned&&!session.timing.config.lease&&store_erased(&session.timing.clock,sizeof session.timing.clock)&&store_erased(session.timing.rx,sizeof session.timing.rx)&&store_erased(session.timing.tx,sizeof session.timing.tx);session_record[22]=screen_record[17];cp_crypto_wipe(&event_reply,sizeof event_reply);
}
