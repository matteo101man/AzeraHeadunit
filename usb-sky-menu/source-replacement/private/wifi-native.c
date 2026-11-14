typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
#define W(s) L(s)
#include "wire/wifi_mailbox.h"
#undef W
extern H CreateMutexW(void*,int,const W*);
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
extern int UnmapViewOfFile(void*);
extern U32 WaitForSingleObject(H,U32);
extern int ReleaseMutex(H);
extern int CloseHandle(H);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int MoveFileW(const W*,const W*);
extern U32 GetLastError(void);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern H FindWindowW(const W*,const W*);
extern int SendMessageW(H,U32,U32,U32);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern int GetExitCodeProcess(H,U32*);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
static H mutex,map,app,controller;static AWMailbox*mail;
static U32 pi[4],step,checks,requests;
static volatile U32 fixture_version=1;
static U32 read(U32 field){return SendMessageW(controller,0x8401,field,0);}
static void tick(void){if(WaitForSingleObject(mutex,0)==0){mail->heartbeat=GetTickCount();ReleaseMutex(mutex);}Sleep(40);}
static int expect(U32 field,U32 value){U32 start=GetTickCount();while(GetTickCount()-start<5000){if(read(field)==value)return 1;tick();}return 0;}
static void tap(int x,int y){U32 start=GetTickCount();while(GetForegroundWindow()!=app&&GetTickCount()-start<2000){SetForegroundWindow(app);tick();}
 if(GetForegroundWindow()!=app)return;SendMessageW(app,0x201,1,((U32)y<<16)|(U32)x);SendMessageW(app,0x202,0,((U32)y<<16)|(U32)x);}
static void response(unsigned state){
 mail->status[5]=(uint8_t)state;mail->status[7]=0;ab_w32(mail->status+24,ab_u32(mail->status+24)+1);
 mail->ap_generation=ab_u32(mail->status+24);ab_w32(mail->status+28,ab_crc(mail->status,28));
}
static int command(unsigned op){U32 start=GetTickCount(),result;unsigned i;uint8_t packet[112];
 while(GetTickCount()-start<5000){result=WaitForSingleObject(mutex,0);if(result==0||result==0x80){
  mail->heartbeat=GetTickCount();if(mail->pending==1){
   ab_copy(packet,mail->command,112);if(!aw_valid_command(packet,112)||packet[5]!=op||ab_u32(packet+8)!=mail->command_id){ReleaseMutex(mutex);return 0;}
   if(op==AW_JOIN){if(packet[6]!=3||packet[7]!=8){ReleaseMutex(mutex);return 0;}
    for(i=0;i<3;i++)if(packet[12+i]!=(uint8_t)"lab"[i]){ReleaseMutex(mutex);return 0;}
    for(i=0;i<8;i++)if(packet[44+i]!=(uint8_t)"qwertyui"[i]){ReleaseMutex(mutex);return 0;}
    mail->status[16]=192;mail->status[17]=168;mail->status[18]=4;mail->status[19]=2;response(AW_ONLINE);
   }else if(op==AW_OFF){mail->ap_count=0;mail->status[6]=0;ab_zero(mail->status+16,4);response(AW_DISABLED);}
   else response(AW_IDLE);
   ab_zero(packet,sizeof packet);ab_zero(mail->command,sizeof mail->command);mail->pending=0;mail->result=AW_RESULT_ACCEPTED;requests++;
   ReleaseMutex(mutex);return 1;
  }ReleaseMutex(mutex);
 }Sleep(30);}return 0;
}
static void finish(int ok){W text[150];U32 n=0,written,i,j;H file;int published=0;const W*p=ok?L("PASS wifi original-ROM"):L("FAIL wifi original-ROM");
 text[n++]=0xfeff;while(*p)text[n++]=*p++;text[n++]=' ';
 {U32 values[5]={step,checks,requests,GetLastError(),controller?read(165):0};for(i=0;i<5;i++){for(j=0;j<8;j++)text[n++]=L("0123456789ABCDEF")[(values[i]>>(28-4*j))&15];text[n++]=' ';}}
 /* Publish only after close. Host completion polling must never observe an
    empty/in-progress file or contend with the guest's result writer. */
 for(i=0;i<3&&!published;i++){
  int complete=0;file=CreateFileW(L("\\DiskB\\.wifi-result.tmp"),0x40000000u,0,0,2,0x80,0);
  if(file!=(H)0xffffffffu){complete=WriteFile(file,text,n*2,&written,0)&&written==n*2&&FlushFileBuffers(file);
   if(!CloseHandle(file))complete=0;
   if(complete)published=MoveFileW(L("\\DiskB\\.wifi-result.tmp"),L("\\DiskB\\result.txt"));}
  if(!published)Sleep(50);
 }
 if(!published){OutputDebugStringW(L("GM WIFI NATIVE RESULT WRITE FAIL"));ExitThread(9);return;}
 OutputDebugStringW(ok?L("GM WIFI NATIVE PASS"):L("GM WIFI NATIVE FAIL"));ExitThread(ok?0:9);
}
void CollectorEntry(void){U32 start,i,exitcode;uint8_t*p;
 if(fixture_version!=1){finish(0);return;}
 step=1;mutex=CreateMutexW(0,0,L("AzeraBridgeLab.Lock.v1"));map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(AWMailbox),L("AzeraBridgeLab.Wifi.v1"));
 mail=map?(AWMailbox*)MapViewOfFile(map,2,0,0,sizeof(AWMailbox)):0;if(!mutex||!mail||WaitForSingleObject(mutex,1000)!=0){finish(0);return;}
 ab_zero(mail,sizeof(*mail));mail->magic=AW_MAIL_MAGIC;mail->size=sizeof(*mail);mail->generation=1;mail->link=AW_LINK_READY;mail->heartbeat=GetTickCount();
 mail->ap_count=2;p=mail->status;p[0]='A';p[1]='Z';p[2]='W';p[3]='S';p[4]=1;p[6]=2;response(AW_IDLE);
 for(i=0;i<2;i++){p=mail->aps[i];p[0]='A';p[1]='Z';p[2]='W';p[3]='A';p[4]=1;p[5]=3;p[6]=6;p[7]=216;
  p[8]=i?6:3;ab_copy(p+12,i?"garage":"lab",p[8]);ab_w32(p+44,ab_crc(p,44));}ReleaseMutex(mutex);
 step=2;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi)){finish(0);return;}
 start=GetTickCount();while(GetTickCount()-start<10000){app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;tick();}
 if(!app||!controller||read(9)){finish(0);return;}
 step=3;tap(552,448);tap(580,270);if(!expect(17,15)||!expect(160,1)||!expect(161,2)||!expect(163,2)){finish(0);return;}checks|=1;
 for(i=0;i<35;i++)tick();
 step=4;tap(100,390);if(!command(AW_SCAN)||!expect(164,0)){finish(0);return;}checks|=2;
 step=5;tap(100,160);if(!expect(17,16)){finish(0);return;}
 for(i=0;i<8;i++)tap(60+(int)i*74,172);
 if(!expect(166,8)){finish(0);return;}checks|=4;
 for(i=0;i<35;i++)tick();
 step=6;tap(100,390);if(!expect(17,15)||!command(AW_JOIN)||!expect(162,AW_ONLINE)||!expect(166,0)){finish(0);return;}checks|=8;
 for(i=0;i<35;i++)tick();
 step=7;tap(300,390);if(!command(AW_OFF)||!expect(162,AW_DISABLED)||!expect(163,0)){finish(0);return;}checks|=16;
 step=8;SendMessageW(app,0x10,0,0);if(WaitForSingleObject((H)pi[0],5000)!=0||!GetExitCodeProcess((H)pi[0],&exitcode)||exitcode){finish(0);return;}checks|=32;
 controller=0;UnmapViewOfFile(mail);CloseHandle(map);CloseHandle(mutex);CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);finish(1);
}
