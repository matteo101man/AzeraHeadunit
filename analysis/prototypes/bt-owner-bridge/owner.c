#include "protocol.h"
extern AB_H LoadLibraryW(const AB_W*);
extern void *GetProcAddressW(AB_H,const AB_W*);
extern int IsPrimaryThread(void);
extern int ReadProcessMemory(AB_H,const void*,void*,AB_U32,AB_U32*);
extern AB_U32 GetWindowThreadProcessId(AB_H,AB_U32*);
extern AB_H OpenProcess(AB_U32,int,AB_U32);
extern int RegisterClassW(const void*);
extern AB_H CreateWindowExW(AB_U32,const AB_W*,const AB_W*,AB_U32,int,int,int,int,AB_H,AB_H,AB_H,void*);
extern int DefWindowProcW(AB_H,AB_U32,AB_U32,AB_U32);
extern void OutputDebugStringW(const AB_W*);
extern AB_U32 GetFileAttributesW(const AB_W*);
extern int CreateDirectoryW(const AB_W*,void*);
extern AB_U32 GetTickCount(void);
extern void EnterCriticalSection(void*);
extern void LeaveCriticalSection(void*);
/* Generated from this exact input, by the hash-checked builder. */
#include "anchors.h"
static AB_H instance,hmi,endpoint,self_process;
static AB_U32 owner_thread,last_sequence;
static int verified,in_operation;
static void *resolved[21];
extern const AB_W *ab_import_names[21];
static AB_U32 current_thread(void){return IsPrimaryThread()?1u:0u;}
static int zero(void){return 0;}
static void debug_value(const AB_W *prefix,AB_U32 value){AB_W text[120];AB_U32 i=0,j;
 while(prefix[i]&&i<100){text[i]=prefix[i];i++;}
 for(j=0;j<8;j++){AB_U32 n=(value>>((7-j)*4))&15;text[i++]=(AB_W)(n<10?'0'+n:'A'+n-10);}
 text[i++]=13;text[i++]=10;text[i]=0;OutputDebugStringW(text);
}
static int read_at(AB_U32 address,void *to,AB_U32 length){
 AB_U32 got=0;if(!address||address+length<address||!self_process)return 0;
 return ReadProcessMemory(self_process,(const void*)address,to,length,&got)&&got==length;
}
static int verify_image(void){unsigned char actual[32];AB_U32 i,j;
 for(i=0;i<AB_ANCHORS;i++){
  debug_value((const AB_W*)L"ABH: checking anchor ",ab_anchor_va[i]);
  if(!read_at(ab_anchor_va[i],actual,32)){
   debug_value((const AB_W*)L"ABH: unreadable anchor ",ab_anchor_va[i]);return 0;
  }
  for(j=0;j<32;j++)if(actual[j]!=ab_anchor_bytes[i][j]){
   debug_value((const AB_W*)L"ABH: mismatched anchor ",ab_anchor_va[i]+j);
   debug_value((const AB_W*)L"ABH: actual byte ",actual[j]);debug_value((const AB_W*)L"ABH: expected byte ",ab_anchor_bytes[i][j]);return 0;
  }
 }return 1;
}
static AB_U32 controller(void){AB_U32 c=0;if(!read_at(0xb5a70u,&c,4)||!c)return 0;return c;}
static AB_U32 byte_at(AB_U32 address,int *ok){unsigned char b=0;
 if(!read_at(address,&b,1))*ok=0;return b;
}
static int command_owner_ready(AB_U32 c){AB_U32 holder=0,queue=0,pending=0;
 return read_at(c+0x2cbc,&holder,4)&&holder&&read_at(holder,&queue,4)&&queue&&
        read_at(queue+0x84218,&pending,4)&&pending<1024;
}
static int call_owner_ready(AB_U32 c){AB_U32 p=0,probe=0,i;const AB_U32 offsets[3]={0x2cc0,0x2ce4,0x2cd4};
 if(!command_owner_ready(c))return 0;
 for(i=0;i<3;i++)if(!read_at(c+offsets[i],&p,4)||!p||!read_at(p,&probe,4))return 0;
 return 1;
}
extern AB_H CreateFileMappingW(AB_H,void*,AB_U32,AB_U32,AB_U32,const AB_W*);
extern void *MapViewOfFile(AB_H,AB_U32,AB_U32,AB_U32,AB_U32);
static AB_SNAP *snap;
/* One read-only pass over the same owner fields STATE serves, using bulk
 * ReadProcessMemory reads (~6 syscalls instead of ~35) for low IPC latency. */
static AB_U32 snapshot(AB_U32 c,AB_U32 ui,AB_U32 slot,AB_U32 count,AB_U32 sequence){
 unsigned char st[16],recs[8+5*0x5c],ca[18],info[0x66],uib[16],mgr_st[3];
 AB_U32 i,k,mgr=0;unsigned char init=0,follow=0;
 if(!snap){AB_H m=CreateFileMappingW((AB_H)0xffffffffu,0,4,0,sizeof(AB_SNAP),AB_SNAP_NAME);if(m)snap=(AB_SNAP*)MapViewOfFile(m,2,0,0,sizeof(AB_SNAP));if(!snap)return AB_NOT_READY;}
 snap->complete=0;snap->sequence=0;snap->magic=AB_SNAP_MAGIC;snap->bytes=sizeof(AB_SNAP);
 if(!read_at(c+0xd14,st,sizeof st)||!read_at(c+0x9b8,recs,sizeof recs)||!read_at(c+0x2aa5,ca,sizeof ca)||
    !read_at(ui+0x2411,uib,sizeof uib)||!read_at(c+0x13c,info,sizeof info))return AB_NOT_READY;
 snap->module=st[0];snap->connection=st[3];snap->call_state=st[8];snap->field3=st[9];
 snap->playback=uib[15];snap->slot=slot;snap->count=count;snap->s3=snap->s5=0;
 if(slot<count){const unsigned char*r=recs+8+slot*0x5c;snap->s3=r[0x41];snap->s5=r[0x43];}
 snap->discoverable=recs[0];snap->pending=recs[2];
 snap->calls=ca[0];snap->mic=ca[15];snap->audio=ca[17];
 snap->pin=0xffffffffu;
 if(!info[0x64]){AB_U32 n=0;for(k=0;k<4&&info[0x60+k]>='0'&&info[0x60+k]<='9';k++)n=n*10+info[0x60+k]-'0';if(k==4)snap->pin=n;}
 for(i=0;i<5;i++){unsigned char*nm=snap->names[i];
  for(k=0;k<36;k++)nm[k]=0;snap->identity[i]=0;
  for(k=0;k<12;k++)snap->addresses[i][k]=0;
  if(i<count){const unsigned char*r=recs+8+i*0x5c;
   snap->identity[i]=(AB_U32)r[0]|((AB_U32)r[1]<<8)|((AB_U32)r[2]<<16);
   for(k=0;k<33;k++)nm[k]=r[0x17+k];
   for(k=0;k<12;k++)snap->addresses[i][k]=r[3+k];}}
 for(k=0;k<12;k++)snap->address[k]=slot<count?snap->addresses[slot][k]:0;
 snap->pair_ui=uib[0];snap->pin_mode=info[0x65];
 for(k=0;k<23;k++)snap->firmware[k]=info[k];snap->firmware[23]=0;
 snap->init_done=read_at(c+0x2f94,&init,1)?(AB_U32)(init!=0):0u;
 snap->auto_busy=0;
 if(read_at(c+0x2ce8,&follow,1)&&(follow==0x13||follow==0x14||follow==0x40))snap->auto_busy=1;
 if(!snap->auto_busy&&read_at(c+0x2cdc,&mgr,4)&&mgr&&read_at(mgr+0x160,mgr_st,3)&&(mgr_st[0]||mgr_st[2]))snap->auto_busy=1;
 for(k=0;k<48;k++)snap->caller_name[k]=0;
 for(k=0;k<36;k++)snap->caller_number[k]=0;
 if(snap->call_state!=255||snap->calls){unsigned char crec[0xd8];AB_U32 ci=ca[1]<2?ca[1]:0;
  if(read_at(c+0x2654+ci*0xd8u,crec,sizeof crec)){
   for(k=0;k<47;k++){AB_W ch=(AB_W)crec[k*2]|((AB_W)crec[k*2+1]<<8);if(!ch)break;snap->caller_name[k]=ch>=32&&ch!=127?ch:(AB_W)' ';}
   for(k=0;k<33;k++){unsigned char ch=crec[0xb0+k];if(!ch)break;if(ch>=32&&ch<127)snap->caller_number[k]=ch;}}}
 snap->sequence=sequence;snap->complete=1;return AB_VALUE|1u;}
AB_U32 AbRequest(const AB_REQUEST *r){AB_U32 c,ui,slot,count,module,connection,call,voice,s3,s5;int ok=1;
 if(!r||r->magic!=AB_MAGIC||r->version!=AB_VERSION||r->bytes!=sizeof(*r)||!r->sequence)return AB_BAD_REQUEST;
 if(current_thread()!=owner_thread)return AB_WRONG_THREAD;
 if(!verified||!(c=controller()))return AB_NOT_READY;
 if(r->operation==AB_PING)return AB_VALUE|AB_VERSION;
 if(r->operation>AB_DIAL&&r->operation!=AB_SNAPSHOT&&r->operation!=AB_DISCONNECT&&r->operation!=AB_REMOVE)return AB_UNSUPPORTED;
 slot=byte_at(c+0xcb2,&ok);count=byte_at(c+0xcb4,&ok);
 if(!ok||count>5)return AB_NOT_READY;
 if(!read_at(c+0x2ccc,&ui,4)||!ui)return AB_NOT_READY;
 module=byte_at(c+0xd14,&ok);connection=byte_at(c+0xd17,&ok);
 call=byte_at(ui+0x2409,&ok);voice=byte_at(ui+0x240c,&ok);
 s3=s5=0;if(slot<count){s3=byte_at(c+0x9c0+slot*0x5c+0x41,&ok);s5=byte_at(c+0x9c0+slot*0x5c+0x43,&ok);}
 if(!ok)return AB_NOT_READY;
 if(r->operation==AB_SNAPSHOT)return r->argument?AB_BAD_REQUEST:snapshot(c,ui,slot,count,r->sequence);
 if(r->operation==AB_STATE){AB_U32 v;
  if(r->argument>=200&&r->argument<204){AB_U32 packed=0;
   if(slot>=count||!read_at(c+0x9c0+slot*0x5c+3+(r->argument-200)*3,&packed,3))return AB_NOT_READY;
   return AB_VALUE|packed;
  }
  if(r->argument>=19&&r->argument<=21){v=byte_at(c+(r->argument==19?0x2ab4:r->argument==20?0x2ab6:0x2aa5),&ok);return ok?AB_VALUE|v:AB_NOT_READY;}
  if(r->argument>=100&&r->argument<180){AB_U32 packed=0,index=(r->argument-100)/16,chunk=(r->argument-100)%16;
   if(index>=count||chunk>=11)return AB_BAD_REQUEST;
   if(!read_at(c+0x9c0+index*0x5c+0x17+chunk*3,&packed,3))return AB_NOT_READY;
   return AB_VALUE|packed;
  }
  if(r->argument==9||r->argument==16){v=byte_at(c+(r->argument==9?0x9b8:0x9ba),&ok);return ok?AB_VALUE|v:AB_NOT_READY;}
  if(r->argument==18){unsigned char pin[5];AB_U32 n=0,i;
   if(!read_at(c+0x19c,pin,5)||pin[4])return AB_NOT_READY;
   for(i=0;i<4;i++){if(pin[i]<'0'||pin[i]>'9')return AB_NOT_READY;n=n*10+pin[i]-'0';}
   return AB_VALUE|n;
  }
  if(r->argument>=10&&r->argument<15){AB_U32 identity=0,index=r->argument-10;
   if(index>=count||!read_at(c+0x9c0+index*0x5c,&identity,3))return AB_NOT_READY;
   return AB_VALUE|identity;
  }
  if(r->argument>8)return AB_BAD_REQUEST;
  if((r->argument==5||r->argument==6)&&slot>=count)return AB_NOT_READY;
  if(r->argument<4)v=byte_at(c+0xd14+(r->argument==0?0:r->argument==1?3:r->argument==2?8:9),&ok);
  else if(r->argument==4)v=byte_at(ui+0x2420,&ok);
  else v=r->argument==5?s3:r->argument==6?s5:r->argument==7?slot:count;
  return ok?AB_VALUE|v:AB_NOT_READY;
 }
 if(r->operation==AB_REMOVE){AB_U32 identity=0,follow;unsigned char index=(unsigned char)(r->argument&7);
  if(in_operation||call||voice)return AB_BUSY;
  if(module!=1)return AB_DISCONNECTED;
  if(!command_owner_ready(c))return AB_NOT_READY;
  if(index>=count||r->argument>>27)return AB_BAD_REQUEST;
  if(!read_at(c+0x9c0+index*0x5c,&identity,3)||identity!=(r->argument>>3))return AB_BAD_REQUEST;
  follow=byte_at(c+0x2ce8,&ok);if(!ok)return AB_NOT_READY;
  if(follow==0x13||follow==0x14||follow==0x40)return AB_BUSY;
  if(r->sequence==last_sequence)return AB_REPLAY;
  last_sequence=r->sequence;in_operation=1;
  ((int(*)(AB_U32,int,unsigned char*))0x68ee0u)(c,0,&index);
  in_operation=0;return AB_OK;
 }
 if(r->operation==AB_DISCONNECT){AB_U32 identity=0,sender=0,queue=0,follow;unsigned char index=(unsigned char)(r->argument&7),id[3];
  if(in_operation||call||voice)return AB_BUSY;
  if(module!=1)return AB_DISCONNECTED;
  if(!command_owner_ready(c))return AB_NOT_READY;
  if(index>=count||r->argument>>27)return AB_BAD_REQUEST;
  if(!read_at(c+0x9c0+index*0x5c,&identity,3)||identity!=(r->argument>>3))return AB_BAD_REQUEST;
  if(connection!=1||index!=slot)return AB_DISCONNECTED;
  follow=byte_at(c+0x2ce8,&ok);if(!ok)return AB_NOT_READY;
  if(follow==0x13||follow==0x14||follow==0x40)return AB_BUSY;   /* switch / delete in progress */
  if(!read_at(c+0x2cbc,&sender,4)||!sender||!read_at(sender,&queue,4)||!queue||!read_at(c+0x9c0+index*0x5c,id,3))return AB_NOT_READY;
  if(r->sequence==last_sequence)return AB_REPLAY;
  last_sequence=r->sequence;in_operation=1;
  ((int(*)(AB_U32,int,int,int,int,int,int))0x88b04u)(queue,0,0x19,2,id[2],(int)(short)(id[0]|(id[1]<<8)),0);
  *(volatile unsigned char*)(c+0x2a92)=0;   /* no automatic reconnect */
  in_operation=0;return AB_OK;
 }
 if(r->operation>=AB_ANSWER){AB_U32 state=byte_at(c+0xd1c,&ok);int op,result;unsigned char tone;
  if(r->operation==AB_DIAL)return AB_BAD_REQUEST;
  if(!ok||slot>=count||!call_owner_ready(c))return AB_NOT_READY;
  if(module!=1||connection!=1)return AB_DISCONNECTED;
  if(in_operation||voice)return AB_BUSY;
  if(r->operation==AB_ANSWER){if(r->argument)return AB_BAD_REQUEST;if(state!=4&&state!=5)return AB_BUSY;op=2;}
  else if(r->operation==AB_HANGUP){if(r->argument)return AB_BAD_REQUEST;if(state>5&&state!=8)return AB_BUSY;op=3;}
  else if(r->operation==AB_DTMF){tone=(unsigned char)r->argument;if(r->argument>127||!((tone>='0'&&tone<='9')||tone=='*'||tone=='#'))return AB_BAD_REQUEST;if(state!=0)return AB_BUSY;op=8;}
  else if(r->operation==AB_MIC){if(r->argument>1)return AB_BAD_REQUEST;if(state!=0)return AB_BUSY;op=r->argument?13:12;}
  else {if(r->argument>1)return AB_BAD_REQUEST;if(state!=0)return AB_BUSY;op=r->argument?5:4;}
  if(r->sequence==last_sequence)return AB_REPLAY;
  last_sequence=r->sequence;in_operation=1;
  result=((int(*)(AB_U32,int,int,unsigned char*,int))0x6dc3cu)(c,0,op,r->operation==AB_DTMF?&tone:0,0);
  in_operation=0;return result==0?AB_OK:AB_REJECTED;
 }
 if(r->operation>=AB_CONNECT_SAVED){AB_U32 manager=0;unsigned char index;
  if(in_operation||call||voice)return AB_BUSY;
  if(module!=1)return AB_DISCONNECTED;
  if(!command_owner_ready(c))return AB_NOT_READY;
  if(!read_at(c+0x2cdc,&manager,4)||!manager)return AB_NOT_READY;
  if(r->operation==AB_CONNECT_SAVED){AB_U32 identity=0;
   index=(unsigned char)(r->argument&7);if(index>=count||r->argument>>27)return AB_BAD_REQUEST;
   if(!read_at(c+0x9c0+index*0x5c,&identity,3)||identity!=(r->argument>>3))return AB_BAD_REQUEST;
   if(byte_at(manager+0x160,&ok)||byte_at(manager+0x162,&ok))return AB_BUSY;
   if(connection==1){AB_U32 follow;if(index==slot)return AB_BAD_REQUEST;   /* already the connected phone */
    follow=byte_at(c+0x2ce8,&ok);if(follow==0x13||follow==0x14||follow==0x40)return AB_BUSY;}
  }else{
   if(r->argument)return AB_BAD_REQUEST;
   if(r->operation==AB_DISCOVERABLE&&(connection==1||count>=5||byte_at(c+0x9b8,&ok)||byte_at(c+0x9ba,&ok)))return AB_BUSY;
   if(r->operation==AB_CANCEL_DISCOVERABLE&&connection==1)return AB_BUSY;
  }
  if(!ok)return AB_NOT_READY;
  if(r->sequence==last_sequence)return AB_REPLAY;
  last_sequence=r->sequence;in_operation=1;
  /* Connect: operation 4. Another phone connected: operation 2, btNeoP's own
   * switch (*PSBD the current phone with follow-up 0x13 = connect this one). */
  if(r->operation==AB_CONNECT_SAVED)((int(*)(AB_U32,int,unsigned char*))0x6d59cu)(c,connection==1?2:4,&index);
  /* The factory "Add phone": PairingOperation 3 makes the car discoverable and
   * connectable (*PSDM=1, *PSCA=1) so the phone finds it. Operation 0 would start
   * an inquiry from the car (*PBDI=1). Cancel: 0x68EE0 operation 4 (*PSDM=0). */
  else if(r->operation==AB_DISCOVERABLE)((int(*)(AB_U32,int))0x69408u)(c,3);
  else ((int(*)(AB_U32,int,unsigned char*))0x68ee0u)(c,4,0);
  in_operation=0;return AB_OK;
 }
 if(r->argument)return AB_BAD_REQUEST;
 if(slot>=count)return AB_NOT_READY;
 if(in_operation||call||voice)return AB_BUSY;
 if(module!=1||connection!=1||(!s3&&!s5))return AB_DISCONNECTED;
 {AB_U32 streamer=0,probe=0;
  if(!command_owner_ready(c)||!read_at(c+0x2ce0,&streamer,4)||!streamer||!read_at(streamer,&probe,4))return AB_NOT_READY;
 }
 /* Sequence provides idempotence for an ambiguous client timeout. No automatic
  * retransmission. Only one Homebrew client is supported by this prototype. */
 if(r->sequence==last_sequence)return AB_REPLAY;
 last_sequence=r->sequence;in_operation=1;
 {int result=((int(*)(AB_U32,AB_U32,AB_U32,AB_U32))0x69770u)(c,0,r->operation,0);
  in_operation=0;return result==-1?AB_REJECTED:AB_OK;}
}
static AB_U32 dial_request(const AB_DIAL_REQUEST*r){AB_U32 c,ui,slot,count,id=0,i,n=0;int ok=1,result;unsigned char *number,*pending;
 if(r->header.magic!=AB_MAGIC||r->header.version!=AB_VERSION||r->header.bytes!=sizeof(*r)||!r->header.sequence||r->header.operation!=AB_DIAL)return AB_BAD_REQUEST;
 for(i=0;i<40;i++){unsigned char ch=r->number[i];if(!ch){n=i;break;}if(!((ch>='0'&&ch<='9')||(i==0&&ch=='+')))return AB_BAD_REQUEST;}
 if(n<3||n>32||(r->number[0]=='+'&&n<4))return AB_BAD_REQUEST;
 for(i=n;i<40;i++)if(r->number[i])return AB_BAD_REQUEST;
 if(current_thread()!=owner_thread)return AB_WRONG_THREAD;
 if(!verified||!(c=controller())||!read_at(c+0x2ccc,&ui,4)||!ui)return AB_NOT_READY;
 slot=byte_at(c+0xcb2,&ok);count=byte_at(c+0xcb4,&ok);
 if(!ok||count>5||slot>=count||r->header.argument>>27||slot!=(r->header.argument&7)||!read_at(c+0x9c0+slot*0x5c,&id,3)||id!=r->header.argument>>3)return AB_BAD_REQUEST;
 if(byte_at(c+0xd14,&ok)!=1||byte_at(c+0xd17,&ok)!=1)return AB_DISCONNECTED;
 if(in_operation||byte_at(ui+0x2409,&ok)||byte_at(ui+0x240c,&ok)||byte_at(c+0xd1c,&ok)!=255||byte_at(c+0x2aa5,&ok))return AB_BUSY;
 if(!ok||!call_owner_ready(c))return AB_NOT_READY;
 /* Probe the complete writable owner buffers before touching either. */
 {unsigned char probe[256];if(!read_at(c+0x2d8c,probe,256)||!read_at(c+0x2e8c,probe,256))return AB_NOT_READY;}
 if(r->header.sequence==last_sequence)return AB_REPLAY;
 last_sequence=r->header.sequence;in_operation=1;number=(unsigned char*)(c+0x2d8c);pending=(unsigned char*)(c+0x2e8c);
 for(i=0;i<256;i++){number[i]=0;pending[i]=0;}for(i=0;i<n;i++)number[i]=r->number[i];
 result=((int(*)(AB_U32,int,int,void*,int))0x6dc3cu)(c,0,0,0,0);
 in_operation=0;return result==0?AB_OK:AB_REJECTED;
}
static int window_proc(AB_H w,AB_U32 message,AB_U32 wp,AB_U32 lp){
 (void)wp;
 if(message==0x4a){AB_COPY copy;AB_REQUEST request;
  if(!lp||!read_at(lp,&copy,sizeof(copy))||!copy.data)return AB_BAD_REQUEST;
  if(copy.tag==AB_DIAL_COPYDATA){AB_DIAL_REQUEST dial;if(copy.bytes!=sizeof(dial)||!read_at((AB_U32)copy.data,&dial,sizeof(dial)))return AB_BAD_REQUEST;return (int)dial_request(&dial);}
  if(copy.tag!=AB_COPYDATA||copy.bytes!=sizeof(request))return AB_BAD_REQUEST;
  /* Windows owns the WM_COPYDATA mapping only for this synchronous call. */
  if(!read_at((AB_U32)copy.data,&request,sizeof(request)))return AB_BAD_REQUEST;
  return (int)AbRequest(&request);
 }return DefWindowProcW(w,message,wp,lp);
}
static void ensure_endpoint(void){AB_U32 pid=0;
 struct {AB_U32 style;void *proc;int cls_extra,wnd_extra;AB_H inst,icon,cursor,background;const AB_W *menu,*name;} wc;
 if(owner_thread)return;
 OutputDebugStringW((const AB_W*)L"ABH: entering owner setup\r\n");
 owner_thread=1;
 if(!current_thread()){OutputDebugStringW((const AB_W*)L"ABH: HMI not on primary thread; disabled\r\n");return;}
 wc.style=0;wc.proc=(void*)window_proc;wc.cls_extra=wc.wnd_extra=0;wc.inst=instance;
 wc.icon=wc.cursor=wc.background=0;wc.menu=0;wc.name=AB_CLASS;
 if(!RegisterClassW(&wc))return;
 endpoint=CreateWindowExW(0,AB_CLASS,AB_CLASS,0,0,0,0,0,0,0,instance,0);
 if(!endpoint){OutputDebugStringW((const AB_W*)L"ABH: endpoint creation failed\r\n");return;}
 GetWindowThreadProcessId(endpoint,&pid);self_process=OpenProcess(0x10,0,pid);
 if(!self_process){OutputDebugStringW((const AB_W*)L"ABH: owner process handle failed\r\n");return;}
 verified=verify_image();OutputDebugStringW((const AB_W*)(verified?L"ABH: verified owner endpoint on HMI thread\r\n":L"ABH: owner image read/signature failed; disabled\r\n"));
}
/* Bluetooth module trace (opt-in): with \DiskB\BT-TRACE.txt on the USB stick,
 * btNeoP's own driver log (logger *(c+0x2cb8): enable byte +0x54, file object
 * +0x3c, opener 0x8EA10, toggle 0x89A3C, writer 0x89A98) is pointed at
 * \DiskB\GMarketLogs\bt-module-trace-N.txt. The driver then records every line
 * the CK5050 module sends (0x88588 logs each received line before parsing,
 * "Unknown event" included) and every command it is sent. Read-only toward the
 * module: nothing extra is sent. Stops itself after 15 minutes (1 minute with
 * \DiskB\BT-TRACE-1MIN.txt, for tests) and closes the file, so pulling the stick
 * afterwards loses nothing. */
static AB_U32 trace_logger,trace_started,trace_next,trace_tries,trace_length;
static void trace_start(void){AB_U32 c,l=0,i,k;unsigned char on=1,open=1;char path[64];AB_W wide[64];
 static const char base[]="\\DiskB\\GMarketLogs\\bt-module-trace-";
 if(trace_logger||trace_tries>=12||(trace_tries&&(int)(GetTickCount()-trace_next)<0))return;
 trace_next=GetTickCount()+5000u;trace_tries++;   /* every 5 s for the first minute */
 if(!verified||!(c=controller()))return;
 if(GetFileAttributesW((const AB_W*)L"\\DiskB\\BT-TRACE.txt")!=0xffffffffu)trace_length=900000u;
 else if(GetFileAttributesW((const AB_W*)L"\\DiskB\\BT-TRACE-1MIN.txt")!=0xffffffffu)trace_length=60000u;
 else return;
 if(!read_at(c+0x2cb8,&l,4)||!l||!read_at(l+0x54,&on,1)||!read_at(l+0x3c+0x10,&open,1))return;
 if(on||open){OutputDebugStringW((const AB_W*)L"ABH: driver log already active; trace skipped\r\n");return;}
 CreateDirectoryW((const AB_W*)L"\\DiskB\\GMarketLogs",0);
 for(i=1;i<100;i++){k=0;while(base[k]){path[k]=base[k];k++;}
  if(i>=10)path[k++]=(char)('0'+i/10);path[k++]=(char)('0'+i%10);
  path[k++]='.';path[k++]='t';path[k++]='x';path[k++]='t';path[k]=0;
  for(k=0;path[k];k++)wide[k]=(AB_W)path[k];wide[k]=0;
  if(GetFileAttributesW(wide)==0xffffffffu)break;}
 if(i>=100)return;
 EnterCriticalSection((void*)l);
 open=(unsigned char)((AB_U32(*)(AB_U32,const char*))0x8ea10u)(l+0x3c,path);
 LeaveCriticalSection((void*)l);
 if(!open){OutputDebugStringW((const AB_W*)L"ABH: trace file open failed\r\n");return;}
 ((void(*)(AB_U32))0x89a3cu)(l);   /* enable: +0x54 0 -> 1 */
 trace_logger=l;trace_started=GetTickCount();
 ((void(*)(AB_U32,int,const char*,const char*))0x89a98u)(l,3,"%s",trace_length>60000u?"G Market: Bluetooth module trace started (15 min)":"G Market: Bluetooth module trace started (1 min)");
}
static void trace_check(void){unsigned char on=0;AB_U32 l=trace_logger;
 if(!l||(AB_U32)(GetTickCount()-trace_started)<trace_length)return;
 trace_logger=0xffffffffu;   /* once per run */
 if(read_at(l+0x54,&on,1)&&on){
  ((void(*)(AB_U32,int,const char*,const char*))0x89a98u)(l,3,"%s","G Market: trace stopped; file closed");
  ((void(*)(AB_U32))0x89a3cu)(l);}   /* disable first: a writer past its check then sees the file closed */
 EnterCriticalSection((void*)l);
 ((void(*)(AB_U32))0x8eb98u)(l+0x3c);   /* original close: fclose, FILE* and open flag cleared */
 LeaveCriticalSection((void*)l);
}
void *AbResolve(AB_U32 index){
 if(index>=21)return (void*)zero;
 if(!hmi){AB_U32 i;hmi=LoadLibraryW((const AB_W*)L"\\DiskA\\Shared\\hmi.dll");
  if(!hmi){OutputDebugStringW((const AB_W*)L"ABH: original HMI load failed\r\n");return (void*)zero;}
  for(i=0;i<21;i++){resolved[i]=GetProcAddressW(hmi,ab_import_names[i]);if(!resolved[i]){hmi=0;OutputDebugStringW((const AB_W*)L"ABH: original HMI export missing\r\n");return (void*)zero;}}
 }
 /* First GetMessage runs after btNeo startup on its UI thread. Forward every
  * original HMI call, with registers/stack preserved by the assembly thunks. */
 if(index==18){ensure_endpoint();if(!trace_logger)trace_start();else if(trace_logger!=0xffffffffu)trace_check();}
 return resolved[index]?resolved[index]:(void*)zero;
}
int DllEntry(AB_H module,AB_U32 reason,void *reserved){(void)reserved;
 if(reason==1)instance=module;return 1;
}
