/* Private original-ROM virtual USB peer. No file-transfer receiver or success
 * response is implemented here; the real GMarket worker produces all replies. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
#define W(s) L(s)
#include "wire/mailbox.h"
#undef W
extern H CreateMutexW(void*,int,const W*);
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void* MapViewOfFile(H,U32,U32,U32,U32);
extern int UnmapViewOfFile(void*);
extern U32 WaitForSingleObject(H,U32);
extern int ReleaseMutex(H);
extern int CloseHandle(H);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int DeleteFileW(const W*);
extern int MoveFileW(const W*,const W*);
extern U32 GetLastError(void);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern H FindWindowW(const W*,const W*);
extern int SendMessageW(H,U32,U32,U32);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern U32 GetTickCount(void);
extern void Sleep(U32);
static void pen_tap(H h,U32 point){U32 start=GetTickCount();while(GetForegroundWindow()!=h&&GetTickCount()-start<2000){SetForegroundWindow(h);Sleep(40);}if(GetForegroundWindow()!=h)return;SendMessageW(h,0x201,1,point);SendMessageW(h,0x202,0,point);}
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern int GetExitCodeProcess(H,U32*);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
static H mutex,map,app,controller;static ABMailbox*mail;
static U32 stage,fault,received,acknowledged,epoch,input_serial=1,output_serial=1;
static U32 pi[4],out_pending,link_counter,link_at,link_ready,status_counter;
static U32 accepted_serial,accepted_crc;
static uint8_t output_frame[20];
static int lock(void){U32 r=WaitForSingleObject(mutex,0);return r==0||r==0x80;}
static int read_record(const W*path,uint8_t*out,U32 n){
 H h;U32 got=0;int ok;h=CreateFileW(path,0x80000000u,3,0,3,0,0);if(h==(H)0xffffffffu)return 0;
 ok=ReadFile(h,out,n+1,&got,0)&&got==n;if(!CloseHandle(h))ok=0;return ok;
}
static int write_record(const W*path,const uint8_t*data,U32 n){
 H h;U32 got=0;int ok;h=CreateFileW(path,0x40000000u,3,0,2,0x80,0);if(h==(H)0xffffffffu)return 0;
 ok=WriteFile(h,data,n,&got,0)&&got==n;if(ok)ok=FlushFileBuffers(h);if(!CloseHandle(h))ok=0;return ok;
}
static U32 read_batch(const W*path,uint8_t*out){H h;U32 got=0;int ok;
 h=CreateFileW(path,0x80000000u,3,0,3,0,0);if(h==(H)0xffffffffu)return 0;
 ok=ReadFile(h,out,501,&got,0);if(!CloseHandle(h))ok=0;return ok&&got>=40&&got<=500?got:0;
}
static int write_ack(const W*path,const uint8_t*data){W pending[120];U32 i=0;const W*suffix=L(".pending");uint8_t existing[21];
 if(read_record(path,existing,20)){for(i=0;i<20;i++)if(existing[i]!=data[i])break;if(i==20)return 1;}
 i=0;while(path[i]){pending[i]=path[i];i++;}while((*((pending+i++))=*suffix++));
 return write_record(pending,data,20)&&MoveFileW(pending,path);
}
static int valid(const uint8_t*p,const char*magic,U32 n){U32 i;for(i=0;i<4;i++)if(p[i]!=(uint8_t)magic[i])return 0;return ab_crc(p,n-4)==ab_u32(p+n-4);}
static void seal(uint8_t*p,U32 n){ab_w32(p+n-4,ab_crc(p,n-4));}
static void input_path(W*out,U32 serial,const W*suffix){
 const W*p=L("\\DiskB\\Relay\\p2c-");U32 i;while((*out++=*p++));out--;
 for(i=0;i<8;i++)*out++=L("0123456789ABCDEF")[(serial>>(28-4*i))&15];while((*out++=*suffix++));
}
static void publish_status(void){uint8_t b[49]={0};
 ab_copy(b,"AZC1",4);ab_w32(b+4,++status_counter);ab_w32(b+8,epoch);ab_w32(b+12,link_ready);
 ab_w32(b+16,controller?(U32)SendMessageW(controller,0x8401,130,0):0);ab_w32(b+20,fault);
 ab_w32(b+24,received);ab_w32(b+28,acknowledged);
 ab_w32(b+32,controller?(U32)SendMessageW(controller,0x8401,132,0):0);
 ab_w32(b+36,controller?(U32)SendMessageW(controller,0x8401,135,0):0);
 ab_w32(b+40,controller?(U32)SendMessageW(controller,0x8401,133,0):0);seal(b,48);
 write_record(L("\\DiskB\\Relay\\ce-ready.azstate"),b,48);
}
static void finish(int ok){W text[180];U32 n=0,written,i,j;H file;const W*p=ok?L("PASS combined phone bridge"):L("FAIL combined phone bridge");
 text[n++]=0xfeff;while(*p)text[n++]=*p++;text[n++]=' ';
 {U32 values[5]={stage,fault,received,acknowledged,GetLastError()};
  for(i=0;i<5;i++){for(j=0;j<8;j++)text[n++]=L("0123456789ABCDEF")[(values[i]>>(28-4*j))&15];text[n++]=' ';}}
 file=CreateFileW(L("\\DiskB\\result.txt"),0x40000000u,0,0,2,0x80,0);
 if(file!=(H)0xffffffffu){WriteFile(file,text,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 OutputDebugStringW(ok?L("GM COMBINED BRIDGE NATIVE PASS"):L("GM COMBINED BRIDGE NATIVE FAIL"));ExitThread(ok?0:9);
}
void CollectorEntry(void){
 U32 start,now,last_status=0,exitcode=259;uint8_t b[65],packet[501],ack[21];W path[100];int stop=0;
 stage=1;mutex=CreateMutexW(0,0,L("AzeraBridgeLab.Lock.v1"));map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(ABMailbox),L("AzeraBridgeLab.Mail.v1"));
 mail=map?(ABMailbox*)MapViewOfFile(map,2,0,0,sizeof(ABMailbox)):0;if(!mutex||!mail){finish(0);return;}
 if(WaitForSingleObject(mutex,1000)!=0){finish(0);return;}
 ab_zero(mail,sizeof(*mail));mail->magic=AB_MAIL_MAGIC;mail->size=sizeof(*mail);mail->generation=1;mail->state=AB_NO_PHONE;mail->heartbeat=GetTickCount();ReleaseMutex(mutex);
 stage=2;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi)){finish(0);return;}
 start=GetTickCount();while(GetTickCount()-start<10000){app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;Sleep(50);}
 stage=3;if(!app||!controller||SendMessageW(controller,0x8401,9,0)){finish(0);return;}
 pen_tap(app,(460u<<16)|350u);pen_tap(app,(270u<<16)|100u);
 if(SendMessageW(controller,0x8401,17,0)!=14){finish(0);return;}
 pen_tap(app,(310u<<16)|580u);pen_tap(app,(370u<<16)|100u);
 stage=4;start=GetTickCount();
 while(GetTickCount()-start<180000&&!fault){
  now=GetTickCount();
  if(read_record(L("\\DiskB\\Relay\\phone-link.azctl"),b,24)&&valid(b,"AZL1",24)&&ab_u32(b+4)&&ab_u32(b+8)<=1&&ab_u32(b+16)){
   if(ab_u32(b+4)!=epoch){
    if(lock()){
     epoch=ab_u32(b+4);input_serial=ab_u32(b+16);out_pending=0;accepted_serial=0;
     ab_zero(&mail->to_phone,sizeof(mail->to_phone));ab_zero(&mail->from_phone,sizeof(mail->from_phone));
     mail->phone_epoch=epoch;ReleaseMutex(mutex);
     DeleteFileW(L("\\DiskB\\Relay\\c2p.azpkt"));DeleteFileW(L("\\DiskB\\Relay\\c2p.azack"));
    }
   }
   if(ab_u32(b+4)==epoch){if(ab_u32(b+12)!=link_counter){link_counter=ab_u32(b+12);link_at=now;}link_ready=ab_u32(b+8);}
  }
  if((U32)(now-link_at)>2000)link_ready=0;
  if(lock()){mail->state=link_ready?AB_READY:AB_NO_PHONE;mail->heartbeat=now;ReleaseMutex(mutex);}
  if(link_ready){
   input_path(path,input_serial,L(".azpkt"));
   {U32 bytes=read_batch(path,packet);
   if(bytes&&valid(packet,"AZB1",bytes)&&ab_u32(packet+4)==epoch&&ab_u32(packet+8)==input_serial&&ab_u32(packet+12)==bytes-20&&(bytes-20)%20==0){
    int accepted=0;U32 count=(bytes-20)/20,i,crc=ab_u32(packet+bytes-4);
    for(i=0;i<count;i++)if(!ab_valid(packet+16+20*i)){fault=13;break;}if(fault)break;
    if(accepted_serial==input_serial){if(accepted_crc!=crc){fault=13;break;}accepted=1;}
    else if(lock()){
     if(mail->from_phone.head<AB_QUEUE&&mail->from_phone.count+count<=AB_QUEUE){
      ABQueue next=mail->from_phone;accepted=1;
      for(i=0;i<count;i++)if(ab_push(&next,packet+16+20*i)!=1){accepted=0;fault=13;break;}
      if(accepted){mail->from_phone=next;accepted_serial=input_serial;accepted_crc=crc;}
     }ReleaseMutex(mutex);
    }
    if(accepted){
     ab_copy(ack,"AZA1",4);ab_w32(ack+4,epoch);ab_w32(ack+8,input_serial);ab_w32(ack+12,ab_u16(packet+16+(count-1)*20+4));seal(ack,20);
     input_path(path,input_serial,L(".azack"));if(write_ack(path,ack)){input_serial++;received+=count;}
    }
   }}
   if(out_pending&&read_record(L("\\DiskB\\Relay\\c2p.azack"),ack,20)&&valid(ack,"AZA1",20)&&
      ab_u32(ack+4)==epoch&&ab_u32(ack+8)==output_serial&&ab_u32(ack+12)==ab_u16(output_frame+4)){
    if(lock()){
     if(!ab_ack(&mail->to_phone,ab_u16(output_frame+4)))fault=13;
     else{out_pending=0;output_serial++;acknowledged++;}ReleaseMutex(mutex);
     DeleteFileW(L("\\DiskB\\Relay\\c2p.azpkt"));DeleteFileW(L("\\DiskB\\Relay\\c2p.azack"));
    }
   }
   if(!out_pending){
    int have=0;if(lock()){if(mail->to_phone.head<AB_QUEUE&&mail->to_phone.count<=AB_QUEUE)have=ab_peek(&mail->to_phone,output_frame);else fault=13;ReleaseMutex(mutex);}
    if(have){ab_copy(packet,"AZR1",4);ab_w32(packet+4,epoch);ab_w32(packet+8,output_serial);ab_w32(packet+12,20);ab_copy(packet+16,output_frame,20);seal(packet,40);
     if(write_record(L("\\DiskB\\Relay\\c2p.azpkt"),packet,40))out_pending=1;
    }
   }
  }
  if(!last_status||(U32)(now-last_status)>=200){publish_status();last_status=now;}
  if(read_record(L("\\DiskB\\Relay\\ce-stop.azctl"),b,4)&&b[0]=='A'&&b[1]=='Z'&&b[2]=='S'&&b[3]=='1'){stop=1;break;}
  Sleep(10);
 }
 stage=5;link_ready=0;if(lock()){mail->state=AB_NO_PHONE;mail->phone_epoch++;mail->heartbeat=GetTickCount();ReleaseMutex(mutex);}
 SendMessageW(app,0x10,0,0);
 if(WaitForSingleObject((H)pi[0],5000)!=0||!GetExitCodeProcess((H)pi[0],&exitcode)||exitcode){fault=1460;finish(0);return;}
 controller=0;publish_status();UnmapViewOfFile(mail);CloseHandle(map);CloseHandle(mutex);CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);
 stage=6;finish(stop&&!fault&&received&&acknowledged);
}
