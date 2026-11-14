typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
#include "wire/file_transfer.h"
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
extern int CreateDirectoryW(const W*,void*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int DeleteFileW(const W*);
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
static U32 step,last_result,id;static uint16_t sequence=65530;
static U32 pi[4];static char message[193],reply[193];
static uint8_t content[130],readback[131];
static int exchange(unsigned n,char kind,U32 value){
 U32 start=GetTickCount(),r;unsigned off=0,part;uint8_t f[20];ABAssembler assembler={0};int queued=0;
 while(GetTickCount()-start<8000){
  r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){
   mail->heartbeat=GetTickCount();
   if(!queued){
    while(off<n){part=n-off;if(part>8)part=8;
     ab_encode(f,AB_TEXT,sequence++,(!off?AB_START:0)|(off+part==n?AB_END:0),(const uint8_t*)message+off,part);
     if(!ab_push(&mail->from_phone,f)){ReleaseMutex(mutex);return 0;}off+=part;
    }queued=1;
   }
   while(ab_peek(&mail->to_phone,f)){
    ab_ack(&mail->to_phone,ab_u16(f+4));
    if(ab_assemble(&assembler,f)==1){
     unsigned i,len=af_reply(reply,kind,id,value);int ok=assembler.used==len;
     for(i=0;i<len&&ok;i++)if(assembler.bytes[i]!=(uint8_t)reply[i])ok=0;
     if(assembler.used==24)af_number((const char*)assembler.bytes+16,&last_result);
     ReleaseMutex(mutex);return ok;
    }
   }ReleaseMutex(mutex);
  }Sleep(20);
 }return 0;
}
static void finish(int ok){W text[160];U32 n=0,written,i,j;H file;const W*p=ok?L("PASS inbox original-ROM"):L("FAIL inbox original-ROM");
 text[n++]=0xfeff;while(*p)text[n++]=*p++;text[n++]=' ';
 {U32 values[5]={step,last_result,GetLastError(),controller?SendMessageW(controller,0x8401,133,0):0,controller?SendMessageW(controller,0x8401,134,0):0};
  for(i=0;i<5;i++){for(j=0;j<8;j++)text[n++]=L("0123456789ABCDEF")[(values[i]>>(28-4*j))&15];text[n++]=' ';}}
 file=CreateFileW(L("\\DiskB\\result.txt"),0x40000000u,0,0,2,0x80,0);
 if(file!=(H)0xffffffffu){WriteFile(file,text,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 OutputDebugStringW(ok?L("GM PHONE FILES NATIVE PASS"):L("GM PHONE FILES NATIVE FAIL"));ExitThread(ok?0:9);
}
void CollectorEntry(void){U32 start,i,n,got=0,exitcode;H file;char name[30];W path[260];const W*prefix=L("\\DiskB\\GMarketInbox\\");
 for(i=0;i<130;i++)content[i]=(uint8_t)i;
 step=1;mutex=CreateMutexW(0,0,L("AzeraBridgeLab.Lock.v1"));map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(ABMailbox),L("AzeraBridgeLab.Mail.v1"));
 mail=map?(ABMailbox*)MapViewOfFile(map,2,0,0,sizeof(ABMailbox)):0;if(!mutex||!mail){finish(0);return;}
 if(WaitForSingleObject(mutex,1000)!=0){finish(0);return;}
 ab_zero(mail,sizeof(*mail));mail->magic=AB_MAIL_MAGIC;mail->size=sizeof(*mail);mail->generation=1;mail->phone_epoch=42;mail->state=AB_READY;mail->heartbeat=GetTickCount();ReleaseMutex(mutex);
 step=2;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi)){finish(0);return;}
 start=GetTickCount();while(GetTickCount()-start<10000){app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;Sleep(50);}
 step=3;if(!app||!controller||SendMessageW(controller,0x8401,9,0)){finish(0);return;}
 pen_tap(app,(460u<<16)|350u);pen_tap(app,(270u<<16)|100u);
 step=4;if(SendMessageW(controller,0x8401,17,0)!=14||SendMessageW(controller,0x8401,130,0)){finish(0);return;}
 pen_tap(app,(310u<<16)|580u);
 pen_tap(app,(370u<<16)|100u);
 start=GetTickCount();while(GetTickCount()-start<3000){if(WaitForSingleObject(mutex,0)==0){mail->heartbeat=GetTickCount();ReleaseMutex(mutex);}if(SendMessageW(controller,0x8401,131,0))break;Sleep(50);}
 step=5;if(!SendMessageW(controller,0x8401,131,0)){finish(0);return;}
 id=GetTickCount()|1;ab_copy(name,"fixture-",8);af_hex(name+8,id);ab_copy(name+16,".bin",4);name[20]=0;
 n=af_begin(message,id,130,ab_crc(content,130),name,20);
 step=6;if(!exchange(n,'A',0)){finish(0);return;}
 for(i=0;i<130;i+=64){unsigned bytes=130-i;if(bytes>64)bytes=64;
  step=7;n=af_data(message,id,i,content+i,bytes);if(!exchange(n,'A',i+bytes)){finish(0);return;}
 }
 step=8;n=af_end(message,'E',id);if(!exchange(n,'R',0)){finish(0);return;}
 i=0;while(prefix[i]){path[i]=prefix[i];i++;}for(n=0;name[n];n++)path[i++]=(W)name[n];path[i]=0;
 step=9;file=CreateFileW(path,0x80000000u,0,0,3,0,0);
 if(file==(H)0xffffffffu||!ReadFile(file,readback,131,&got,0)||got!=130||!CloseHandle(file)){finish(0);return;}
 for(i=0;i<130;i++)if(readback[i]!=content[i]){finish(0);return;}
 if(!DeleteFileW(path)){finish(0);return;}
 /* Retain the verified result long enough for a fresh native UI capture. */
 Sleep(2000);pen_tap(app,(370u<<16)|580u);
 start=GetTickCount();while(GetTickCount()-start<4000&&SendMessageW(controller,0x8401,130,0))Sleep(20);
 step=10;if(SendMessageW(controller,0x8401,130,0)){finish(0);return;}
 SendMessageW(app,0x10,0,0);
 step=11;if(WaitForSingleObject((H)pi[0],5000)!=0||!GetExitCodeProcess((H)pi[0],&exitcode)||exitcode){finish(0);return;}
 controller=0;UnmapViewOfFile(mail);CloseHandle(map);CloseHandle(mutex);CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);finish(1);
}
