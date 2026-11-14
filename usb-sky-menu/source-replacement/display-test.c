/* Original-ROM synthetic display recipients. Never deploy to the headunit. */
#include "runtime/display.c"
#include "runtime/owners.c"
typedef void* H;typedef unsigned short W;
#define L(s) ((const W*)L##s)
typedef struct{H hwnd;GM_U32 msg,wp,lp,time;int x,y;} MSG;
typedef struct{GM_U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct{GM_U32 tag,bytes;const void*data;} CD;
extern H GetModuleHandleW(const W*);
extern GM_U32 RegisterClassW(const void*);
extern H CreateWindowExW(GM_U32,const W*,const W*,GM_U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,GM_U32,GM_U32,GM_U32);
extern int GetMessageW(MSG*,H,GM_U32,GM_U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern int PostMessageW(H,GM_U32,GM_U32,GM_U32);
extern void PostQuitMessage(int);
extern H CreateThread(void*,GM_U32,GM_U32(*)(void*),void*,GM_U32,GM_U32*);
extern GM_U32 WaitForSingleObject(H,GM_U32);
extern GM_U32 GetWindowThreadProcessId(H,GM_U32*);
extern GM_U32 SendMessageTimeout(H,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32*);
extern GM_U32 GetTickCount(void);
extern void Sleep(GM_U32);
extern GM_U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,GM_U32,GM_U32,void*,GM_U32,GM_U32,H);
extern int WriteFile(H,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern void ExitThread(GM_U32);
static H windows[4],thread;
static const GM_U32 roles[4]={0x70,0x60,0xc9,0xeb};
static GM_DISPLAY_STEP expected;
static volatile GM_U32 receipts,errors;
static GM_U32 transactions;
static int procedure(H h,GM_U32 m,GM_U32 w,GM_U32 l){GM_U32 i,j;const CD*cd;const GM_U8*p;
 if(m==0x4a){cd=(const CD*)l;if(!cd||!cd->data||cd->tag||cd->bytes!=4){errors++;return 0;}p=cd->data;
  for(i=0;i<4;i++)if(h==windows[i])break;
  if(i==4||roles[i]!=expected.recipient){errors++;return 0;}
  for(j=0;j<4;j++)if(p[j]!=expected.packet[j]){errors++;return 0;}
  receipts++;return 1;
 }
 if(m==0x8405){PostQuitMessage(0);return 1;}return DefWindowProcW(h,m,w,l);
}
static void number(W*t,GM_U32*n,GM_U32 value){W digits[12];GM_U32 k=0;do{digits[k++]='0'+value%10;value/=10;}while(value);while(k)t[(*n)++]=digits[--k];}
static void finish(int pass){W t[100];const W*s=pass?L("PASS display synthetic recipients"):L("FAIL display synthetic recipients");GM_U32 n=0,written=0;H f;
 t[n++]=0xfeff;while(*s)t[n++]=*s++;t[n++]=32;t[n++]='T';number(t,&n,transactions);t[n++]=32;t[n++]='R';number(t,&n,receipts);t[n++]=32;t[n++]='E';number(t,&n,errors);
 f=CreateFileW(L("\\DiskB\\display-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(H)0xffffffffu){WriteFile(f,t,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}PostMessageW(windows[0],0x8405,0,0);
}
static GM_U32 worker(void*unused){static const GM_U32 targets[7]={0x60,0x70,0xc9,0x31,0x39,0x42,0x43};GM_DISPLAY state;GM_U32 current,target,flag,result,ticket,response,i,pid=0,actual_pid=0,before,start;CD cd;(void)unused;
 GetWindowThreadProcessId(windows[0],&pid);
 if(!pid||!gm_factory_owners_absent()){finish(0);return 1;}
 gm_display_reset(&state);
 for(current=2;current<=8;current++)for(target=0;target<7;target++)for(flag=0;flag<2;flag++){
  gm_display_observe(&state,current,1,GetTickCount());
  if(gm_display_begin(&state,targets[target],flag,GetTickCount(),5000)!=GM_ACCEPTED){finish(0);return 1;}
  start=GetTickCount();
  while(state.phase==GM_DISPLAY_PENDING&&GetTickCount()-start<6000){
   result=gm_display_next(&state,GetTickCount(),&expected,&ticket);
   if(result==GM_BUSY){Sleep(1);continue;}
   if(result!=GM_OK)break;
   for(i=0;i<4;i++)if(roles[i]==expected.recipient)break;
   if(i==4||!GetWindowThreadProcessId(windows[i],&actual_pid)||actual_pid!=pid){finish(0);return 1;}
   before=receipts;cd.tag=0;cd.bytes=4;cd.data=expected.packet;response=0;
   result=SendMessageTimeout(windows[i],0x4a,0,(GM_U32)&cd,0,1000,&response);
   if(!result||response!=1||receipts!=before+1||errors||gm_display_sent(&state,state.epoch,ticket,GM_SUBMITTED,0,GetTickCount())!=GM_OK){finish(0);return 1;}
  }
  if(state.phase!=GM_DISPLAY_SUBMITTED||state.observed!=current||gm_display_release(&state)!=GM_OK){finish(0);return 1;}transactions++;
 }
 finish(transactions==98&&receipts==386&&!errors&&gm_factory_owners_absent());return 0;
}
void CollectorEntry(void){WC c={0};MSG message={0};GM_U32 i;static const W*names[4]={L("GMDisplayMediaFixture"),L("GMDisplayNavFixture"),L("GMDisplayPhoneFixture"),L("GMDisplayVoiceFixture")};H instance=GetModuleHandleW(0);
 if(GetFileAttributesW(L("\\DiskB\\GM-DISPLAY-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 c.instance=instance;c.proc=(void*)procedure;
 for(i=0;i<4;i++){c.name=names[i];if(!RegisterClassW(&c)){ExitThread(8);return;}windows[i]=CreateWindowExW(0,c.name,c.name,0,0,0,0,0,0,0,instance,0);if(!windows[i]){ExitThread(8);return;}}
 thread=CreateThread(0,0,worker,0,0,0);if(!thread){ExitThread(8);return;}
 while(GetMessageW(&message,0,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
 WaitForSingleObject(thread,1000);CloseHandle(thread);ExitThread(0);
}
