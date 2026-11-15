/* File consumer only; real media protocol/keys/listeners live in production C. */
static CP_SCREEN_SETUP screen;static uint8_t screen_body[1048576],screen_plain[1048576];static U32 screen_record[32],screen_ready;
static void screen_name(W*out,const W*prefix,U32 picture){while(*prefix)*out++=*prefix++;*out++=(W)('0'+epoch);if(picture){*out++='-';*out++=(W)('0'+picture);}*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static int screen_pump(void){U32 r,n,t;const uint8_t*p;W path[100];
 if(screen.bound||screen.closing){if(screen.committed)screen_record[4]=1;r=cp_screen_setup_step(&screen,GetTickCount());if(r==CP_SCREEN_CLOSED)screen_record[9]=1;else if(r!=CP_SCREEN_OK&&r!=CP_SCREEN_WAIT){screen_record[23]=r;return 0;}
  if(r==CP_SCREEN_OK){if(cp_screen_setup_output(&screen,&p,&n,&t,GetTickCount()))return 0;
   if(screen.stream.protocol.kind==CP_SCREEN_CONFIG){if(screen.stream.protocol.codec!=CP_SCREEN_H264||screen.stream.protocol.authenticated)return 0;screen_name(path,L("\\DiskB\\usb-screen-config-"),0);if(!write(path,p,n))return 0;screen_record[6]++;}
   else{if(!screen.stream.protocol.authenticated)return 0;if(epoch==3&&screen_record[5]==6){screen_record[10]=1;screen_record[22]=n;screen_name(path,L("\\DiskB\\usb-screen-held-"),0);if(!screen_ready){if(!write(path,&t,4))return 0;screen_ready=1;}return 1;}if(screen_record[5]>=6)return 0;screen_record[5]++;screen_record[8]+=n;screen_name(path,L("\\DiskB\\usb-screen-frame-"),screen_record[5]);if(!write(path,p,n))return 0;}
   if(cp_screen_setup_consume(&screen,t,GetTickCount()))return 0;
  }
 }return 1;
}
static void screen_before_stop(void){screen_record[7]=(U32)screen.stream.received;screen_record[11]=screen.prepared;screen_record[12]=screen.started;screen_record[13]=screen.stream.protocol.ready;screen_record[14]=rtsp.active;screen_record[15]=screen.stream.protocol.active;screen_record[25]=screen.stream.protocol.counter;}
static void screen_after_stop(void){U32 i;cp_screen_setup_stop(&screen);for(i=0;screen.closing&&i<100;i++){cp_screen_setup_step(&screen,GetTickCount());Sleep(2);}
 screen_record[16]=!screen.bound&&!screen.opened&&!screen.prepared&&!screen.closing&&!screen.control&&!screen.config.lease;screen_record[17]=store_erased(screen_body,sizeof screen_body)&&store_erased(screen_plain,sizeof screen_plain)&&store_erased(screen.key,32)&&store_erased(screen.stream.protocol.key,32);screen_record[18]=!screen.stream.active&&!screen.stream.owned&&!screen.stream.lease;screen_record[19]=secure_retired();screen_record[24]=!screen.opened;
}
