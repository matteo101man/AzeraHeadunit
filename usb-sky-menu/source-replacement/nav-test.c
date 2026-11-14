/* Emulator-only retained NAV registration capture. No MIM port or raw forwarding. */
#include "runtime/legacy.c"
#include "runtime/nav-owner.c"
typedef void*H;typedef unsigned short W;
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
extern GM_U32 GetWindowThreadProcessId(H,GM_U32*);
extern GM_U32 SendMessageTimeout(H,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32*);
extern H CreateMutexW(void*,int,const W*);
extern H CreateThread(void*,GM_U32,GM_U32(*)(void*),void*,GM_U32,GM_U32*);
extern GM_U32 WaitForSingleObject(H,GM_U32);
extern int ReleaseMutex(H);
extern int CloseHandle(H);
extern GM_U32 GetFileAttributesW(const W*);
extern int CreateProcessW(const W*,W*,void*,void*,int,GM_U32,void*,const W*,void*,void*);
extern H CreateFileW(const W*,GM_U32,GM_U32,void*,GM_U32,GM_U32,H);
extern int WriteFile(H,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(H);
extern GM_U32 GetTickCount(void);
extern GM_U32 GetLastError(void);
extern H OpenProcess(GM_U32,int,GM_U32);
extern void Sleep(GM_U32);
extern void ExitThread(GM_U32);
extern void OutputDebugStringW(const W*);
extern H LoadLibraryW(const W*);
extern void* GetProcAddressW(H,const W*);
extern int FreeLibrary(H);
typedef struct {GM_U32 size,usage,pid;void*heap;GM_U32 module,threads,parent;int priority;GM_U32 flags;W exe[260];GM_U32 membase,key;} GM_PE;
static int eq(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int absent(void){H lib=LoadLibraryW(L("toolhelp.dll")),snapshot;GM_PE p={0};int ok=1,next;
 H(*snap)(GM_U32,GM_U32);int(*first)(H,void*),(*more)(H,void*),(*close_snapshot)(H);
 if(!lib)return 0;snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,L("Process32First"));more=(void*)GetProcAddressW(lib,L("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 snapshot=snap(2,0);if(!snapshot||snapshot==(H)0xffffffffu){FreeLibrary(lib);return 0;}
 p.size=sizeof p;next=first(snapshot,&p);if(!next)ok=0;
 while(next){if(eq(p.exe,L("HGAMedia.exe"))||eq(p.exe,L("UComH_New.exe"))||eq(p.exe,L("btNeoP.exe"))||eq(p.exe,L("HGaPcomH.exe"))||eq(p.exe,L("HGAVoiceHandler.exe"))||eq(p.exe,L("CDPCore.exe"))||eq(p.exe,L("XMDataHandler.exe")))ok=0;p.size=sizeof p;next=more(snapshot,&p);}
 close_snapshot(snapshot);FreeLibrary(lib);return ok;
}

static H window,media,lock,thread;
static GM_NAV_OWNER owner;
static GM_U32 overflow,closing;
static GM_U32 nav_pid,registered,delivered,packets,rejected,launch_ok;
static volatile GM_U32 route_receipts,route_errors;
static const GM_U8 route_packets[5][4]={{0xe0,2,0xde,0xa0},{0x60,2,0x7e,0xa1},{0x71,2,0x59,0xa2},{0x81,2,0x59,0xa3},{0x82,2,0x59,0xa4}};
static void trace(const W*prefix,GM_U32 a,GM_U32 b,GM_U32 c){W text[140];const W*hex=L("0123456789ABCDEF");GM_U32 n=0,i,v[3];v[0]=a;v[1]=b;v[2]=c;
 while(*prefix&&n<90)text[n++]=*prefix++;for(i=0;i<3;i++){GM_U32 j;text[n++]=32;for(j=0;j<8;j++)text[n++]=hex[(v[i]>>(28-j*4))&15];}text[n]=0;OutputDebugStringW(text);
}
static int procedure(H h,GM_U32 m,GM_U32 w,GM_U32 l){
 if(m==0x4a){const CD*cd=(const CD*)l;GM_LEGACY_INPUT copy;GM_U32 result;
  if(!cd)return 0;result=gm_legacy_copy(&copy,cd->tag,cd->bytes,cd->data);
  if(result!=GM_ACCEPTED)return 0;
  if(h==media){GM_U32 i;
   trace(L("GM NAV CAPTURE media receipt kind tag bytes"),copy.kind,copy.tag,copy.bytes);
   if(copy.kind==GM_LEGACY_PACKET&&copy.bytes==4){
    if(route_receipts>=5)route_errors++;
    else{for(i=0;i<4;i++)if(copy.data[i]!=route_packets[route_receipts][i])route_errors++;route_receipts++;}
    trace(L("GM NAV ROUTE fixture receipts errors function"),route_receipts,route_errors,copy.data[2]);
   }
   return 1;
  }
  if(WaitForSingleObject(lock,0)!=0)return 0;
  if(closing){ReleaseMutex(lock);return 0;}
  result=gm_nav_admit(&owner,cd->tag,cd->bytes,cd->data);
  if(result==GM_BUSY)overflow++;ReleaseMutex(lock);return result==GM_ACCEPTED;
 }
 if(m==0x8405){PostQuitMessage(0);return 1;}
 return DefWindowProcW(h,m,w,l);
}
static void finish(int pass){W text[100];const W*s=pass?L("PASS retained NAV registration and introduction"):L("FAIL retained NAV registration and introduction");H file;GM_U32 n=0,written=0;
 text[n++]=0xfeff;while(*s&&n<75)text[n++]=*s++;text[n++]=32;text[n++]='0'+registered;text[n++]=32;text[n++]='0'+delivered;
 text[n++]=32;text[n++]='R';text[n++]='0'+route_receipts;text[n++]=32;text[n++]='E';text[n++]='0'+route_errors;
 file=CreateFileW(L("\\DiskB\\nav-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(file!=(H)0xffffffffu){WriteFile(file,text,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 trace(L("GM NAV CAPTURE final registrations deliveries packets"),registered,delivered,packets);
 PostMessageW(window,0x8405,0,0);
}
static GM_U32 worker(void*unused){GM_U32 pi[4]={0},start,now,pid,result,i;H own_process;GM_LEGACY_INPUT input;GM_NAV_OWNER route_fixture;int have,route_ok=1;(void)unused;
 gm_nav_reset(&owner);pid=0;GetWindowThreadProcessId(media,&pid);own_process=OpenProcess(0x400,0,pid);
 if(gm_nav_expect(&owner,0x70,pid,(GM_U32)own_process)!=GM_OK){finish(0);return 1;}
 input.kind=GM_LEGACY_REGISTER;input.tag=(GM_U32)media;input.bytes=1;input.data[0]=0x70;
 if(gm_nav_process(&owner,&input)!=GM_ACCEPTED){finish(0);return 1;}
 launch_ok=CreateProcessW(L("\\DiskB\\NAVI\\HMA2Navi.exe"),0,0,0,0,0,0,0,0,pi);
 trace(L("GM NAV CAPTURE launch ok pid error"),launch_ok,pi[2],0);
 if(!launch_ok){CloseHandle(own_process);finish(0);return 1;}nav_pid=pi[2];
 if(gm_nav_expect(&owner,0x60,nav_pid,pi[0])!=GM_OK){CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);CloseHandle(own_process);finish(0);return 1;}
 start=GetTickCount();
 while((now=GetTickCount())-start<35000){
  have=0;if(WaitForSingleObject(lock,0)==0){have=gm_nav_pop(&owner,&input);ReleaseMutex(lock);}
  if(have){
   trace(L("GM NAV CAPTURE input kind tag bytes"),input.kind,input.tag,input.bytes);
   trace(L("GM NAV CAPTURE packet first bytes"),input.data[0],input.bytes>1?input.data[1]:0,input.bytes>2?input.data[2]:0);
   if(input.kind==GM_LEGACY_REGISTER){
    pid=0;GetWindowThreadProcessId((H)input.tag,&pid);
    result=gm_nav_process(&owner,&input);
    trace(L("GM NAV CAPTURE authenticated pid expected result"),pid,nav_pid,result);
    if(result==GM_ACCEPTED)registered++;else rejected++;
   }else packets++;
  }
  while((result=gm_nav_send(&owner))!=GM_UNAVAILABLE){
   trace(L("GM NAV CAPTURE delivery bytes API recipient"),owner.last_send.bytes,result,owner.last_send.window);
   if(result==GM_SUBMITTED)delivered++;
   else trace(L("GM NAV CAPTURE delivery error bytes result"),owner.last_error,owner.last_send.bytes,result);
  }
  if(registered&&delivered>=3&&packets)break;Sleep(10);
 }
 /* Exercise the new MCU routing sender against our exact-byte fixture window,
  * separately from the untouched OEM navigation process. No MIM port opens. */
 gm_nav_reset(&route_fixture);pid=0;GetWindowThreadProcessId(media,&pid);
 input.kind=GM_LEGACY_REGISTER;input.tag=(GM_U32)media;input.bytes=1;input.data[0]=0x60;
 if(gm_nav_expect(&route_fixture,0x60,pid,(GM_U32)own_process)!=GM_OK||gm_nav_process(&route_fixture,&input)!=GM_ACCEPTED||gm_nav_send(&route_fixture)!=GM_SUBMITTED)route_ok=0;
 for(i=0;i<5&&route_ok;i++){
  if(gm_nav_mcu(&route_fixture,route_packets[i],4)!=GM_ACCEPTED||gm_nav_send(&route_fixture)!=GM_SUBMITTED||route_receipts!=i+1||route_errors)route_ok=0;
 }
 trace(L("GM NAV ROUTE fixture final pass receipts errors"),route_ok,route_receipts,route_errors);
 gm_nav_reset(&route_fixture);
 if(WaitForSingleObject(lock,1000)!=0){finish(0);return 1;}
 closing=1;gm_nav_reset(&owner);ReleaseMutex(lock);
 CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);CloseHandle(own_process);finish(route_ok&&route_receipts==5&&!route_errors&&registered&&delivered>=3&&!overflow&&absent());return 0;
}
void CollectorEntry(void){WC c={0};MSG message={0};H instance=GetModuleHandleW(0);
 if(GetFileAttributesW(L("\\DiskB\\GM-NAV-EMULATOR-ONLY.marker"))==0xffffffffu||!absent()){ExitThread(8);return;}
 lock=CreateMutexW(0,0,0);if(!lock){ExitThread(8);return;}
 c.instance=instance;c.proc=(void*)procedure;c.name=L("UComH");if(!RegisterClassW(&c)){ExitThread(8);return;}
 window=CreateWindowExW(0,c.name,L("UComH"),0,0,0,0,0,0,0,instance,0);
 c.name=L("GMarketNavFixtureMedia");if(!RegisterClassW(&c)){ExitThread(8);return;}
 media=CreateWindowExW(0,c.name,c.name,0,0,0,0,0,0,0,instance,0);
 if(!window||!media){ExitThread(8);return;}
 thread=CreateThread(0,0,worker,0,0,0);if(!thread){ExitThread(8);return;}
 while(GetMessageW(&message,0,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
 WaitForSingleObject(thread,1000);CloseHandle(thread);CloseHandle(lock);ExitThread(0);
}
