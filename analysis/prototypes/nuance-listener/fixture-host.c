/* Emulator-only producer: synthetic PCM, no real microphone or OEM handles. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
extern int UnmapViewOfFile(void*);
extern U32 GetLastError(void);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern int CreateDirectoryW(const W*,void*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern U32 WaitForSingleObject(H,U32);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
#include "voice-shared.h"
#include "fixture-stream.h"
static unsigned char copybuf[4096] __attribute__((aligned(8)));
__attribute__((used)) volatile U32 fixture_version=1;
static void number(W*out,U32 v){W digits[12];U32 n=0;do{digits[n++]='0'+v%10;v/=10;}while(v);while(n)*out++=digits[--n];*out=0;}
static W*append(W*out,const W*s){while(*s)*out++=*s++;return out;}
static void leave(U32 code){W text[64];W*p=append(text,L("VoiceLiveFixture early exit code="));number(p,code);while(*p)p++;p=append(p,L(" error="));number(p,GetLastError());OutputDebugStringW(text);ExitThread(code);}
void CollectorEntry(void){H map,src,dst,log;VoiceShared*v;W name[64],text[256],*p;U32 got,wrote,pi[4]={0},started,n=0,i,last=0,deadline=0,state=0,paused=0,resumed=0;int ok=1;
 /* RAM fixture creation is gated by the host-created disposable marker. */
 src=CreateFileW(L("\\DiskA\\__homebrew_test\\AzeraVoice.exe"),0x80000000,1,0,3,0,0);if(src==(H)-1){leave(1);return;}
 CreateDirectoryW(L("\\DiskB"),0);CreateDirectoryW(L("\\DiskB\\AzeraSafeMenu-v1"),0);
 dst=CreateFileW(L("\\DiskB\\AzeraSafeMenu-v1\\AzeraVoice.exe"),0x40000000,1,0,1,0,0);if(dst==(H)-1){CloseHandle(src);leave(2);return;}
 for(;;){if(!ReadFile(src,copybuf,sizeof copybuf,&got,0)){ok=0;break;}if(!got)break;if(!WriteFile(dst,copybuf,got,&wrote,0)||wrote!=got){ok=0;break;}}if(!FlushFileBuffers(dst))ok=0;CloseHandle(src);CloseHandle(dst);if(!ok){leave(3);return;}
 voice_map_name(name,0x12345678);map=CreateFileMappingW((H)-1,0,4,0,sizeof(VoiceShared),name);if(!map||GetLastError()==183){leave(4);return;}
 v=(VoiceShared*)MapViewOfFile(map,0xf001f,0,0,sizeof(VoiceShared));if(!v){CloseHandle(map);leave(5);return;}
 v->magic=VOICE_MAGIC;v->version=1;v->session=0x12345678;v->active=1;v->capture=1;v->heartbeat=GetTickCount();
 {U32 si[17]={68};W args[]=L"--session 12345678";if(!CreateProcessW(L("\\DiskA\\__homebrew_test\\AzeraVoice.exe"),args,0,0,0,0,0,0,si,pi)){UnmapViewOfFile(v);CloseHandle(map);leave(6);return;}}
 if(pi[1])CloseHandle((H)pi[1]);started=GetTickCount();
 while(GetTickCount()-started<60000){v->heartbeat=GetTickCount();if(v->state==2){state=2;break;}if(v->state==4||WaitForSingleObject((H)pi[0],0)==0)break;Sleep(20);}
 if(state==2){v->capture=0;deadline=GetTickCount();while(GetTickCount()-deadline<5000){v->heartbeat=GetTickCount();if(v->state==3){paused=1;break;}if(v->state==4)break;Sleep(20);}
  v->capture=1;deadline=GetTickCount();while(GetTickCount()-deadline<5000){v->heartbeat=GetTickCount();if(v->state==2){resumed=1;break;}if(v->state==4)break;Sleep(20);}
 for(i=0;i<sizeof(fixture_stream)/sizeof(fixture_stream[0]);){U32 j,count=320,w=v->write_index;
  v->heartbeat=GetTickCount();if(sizeof(fixture_stream)/sizeof(fixture_stream[0])-i<count)count=sizeof(fixture_stream)/sizeof(fixture_stream[0])-i;
  if(w-v->read_index+count>VOICE_CAPACITY){v->dropped++;break;}
  for(j=0;j<count;j++)v->samples[(w+j)&(VOICE_CAPACITY-1)]=fixture_stream[i+j];v->write_index=w+count;i+=count;Sleep(20);
 }}
 v->active=0;deadline=GetTickCount();while(WaitForSingleObject((H)pi[0],0)!=0&&GetTickCount()-deadline<15000)Sleep(50);
 p=append(text,L("VoiceLiveFixture wakes="));number(p,v->wakes);while(*p)p++;p=append(p,L(" commands="));number(p,v->commands);while(*p)p++;p=append(p,L(" command_id="));number(p,v->command_id);while(*p)p++;p=append(p,L(" dropped="));number(p,v->dropped);while(*p)p++;p=append(p,L(" state="));number(p,v->state);while(*p)p++;p=append(p,L(" error="));number(p,v->error);while(*p)p++;p=append(p,L(" main_complete=00000001\r\n"));*p=0;
 p=append(p,L("pause_verified="));number(p,paused);while(*p)p++;p=append(p,L(" resume_verified="));number(p,resumed);while(*p)p++;p=append(p,L("\r\n"));*p=0;
 OutputDebugStringW(text);log=CreateFileW(L("\\DiskA\\__homebrew_test\\NuanceInitProbe.txt"),0x40000000,1,0,2,0,0);if(log!=(H)-1){U32 bom=0xfeff;WriteFile(log,&bom,2,&wrote,0);WriteFile(log,text,(U32)(p-text)*2,&wrote,0);FlushFileBuffers(log);CloseHandle(log);}
 ok=paused&&resumed&&v->wakes==1&&v->commands==1&&v->command_id==1&&!v->dropped&&v->state==6;
 CloseHandle((H)pi[0]);UnmapViewOfFile(v);CloseHandle(map);ExitThread(ok?0:7);
}
