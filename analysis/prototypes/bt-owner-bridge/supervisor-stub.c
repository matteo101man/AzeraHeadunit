/* Emulator fixture only: give the unchanged supervisor its required UComH
 * window. No MICOM/Parrot replies or audio are simulated here. */
extern AB_H CreateThread(void*,AB_U32,AB_U32(*)(void*),void*,AB_U32,AB_U32*);
extern int RegisterClassW(const void*);
extern AB_H CreateWindowExW(AB_U32,const AB_W*,const AB_W*,AB_U32,int,int,int,int,AB_H,AB_H,AB_H,void*);
extern int DefWindowProcW(AB_H,AB_U32,AB_U32,AB_U32);
extern int GetMessageW(void*,AB_H,AB_U32,AB_U32);
extern int TranslateMessage(const void*);
extern int DispatchMessageW(const void*);
extern void Sleep(AB_U32);
extern int CloseHandle(AB_H);
extern void OutputDebugStringW(const AB_W*);
extern AB_H LoadLibraryW(const AB_W*);
extern void*GetProcAddressW(AB_H,const AB_W*);
extern int FreeLibrary(AB_H);
static AB_U32 AbOwnerCount(void){
 struct{AB_U32 size,usage,pid;void*heap;AB_U32 module,threads,parent;int priority;AB_U32 flags;AB_W exe[260];AB_U32 membase,key;}p={0};
 AB_H lib=LoadLibraryW((const AB_W*)L"toolhelp.dll"),snapshot;AB_U32 count=0;
 AB_H(*snap)(AB_U32,AB_U32);int(*first)(AB_H,void*),(*more)(AB_H,void*),(*close)(AB_H);
 if(!lib)return 0xffffffffu;
 snap=(void*)GetProcAddressW(lib,(const AB_W*)L"CreateToolhelp32Snapshot");first=(void*)GetProcAddressW(lib,(const AB_W*)L"Process32First");more=(void*)GetProcAddressW(lib,(const AB_W*)L"Process32Next");close=(void*)GetProcAddressW(lib,(const AB_W*)L"CloseToolhelp32Snapshot");
 if(!snap||!first||!more||!close){FreeLibrary(lib);return 0xffffffffu;}
 snapshot=snap(0x40000002u,0);p.size=sizeof p;
 if(!snapshot||snapshot==(AB_H)-1||!first(snapshot,&p)){FreeLibrary(lib);return 0xffffffffu;}
 do{AB_W*name=p.exe,*q=p.exe;const AB_W*match=(const AB_W*)L"btNeoP.exe";AB_U32 i=0;p.exe[259]=0;
  while(*q){if(*q=='\\'||*q=='/')name=q+1;q++;}
  while(name[i]&&name[i]==match[i])i++;if(!name[i]&&!match[i])count++;
  p.size=sizeof p;
 }while(more(snapshot,&p));close(snapshot);FreeLibrary(lib);return count;
}
static AB_U32 AbStub(void*unused){
 struct{AB_U32 style;void*proc;int cls,win;AB_H inst,icon,cursor,brush;const AB_W*menu,*name;}c={0};
 struct{AB_H window;AB_U32 msg,wp,lp,time;int x,y;}m;
 (void)unused;c.proc=(void*)DefWindowProcW;c.name=(const AB_W*)L"UComH";
 if(!RegisterClassW(&c)||!CreateWindowExW(0,c.name,c.name,0,0,0,0,0,0,0,0,0))return 1;
 while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return 0;
}
static void AbStubStart(void){AB_H thread=CreateThread(0,0,AbStub,0,0,0);AB_U32 n;
 if(thread)CloseHandle(thread);
 for(n=0;n<40&&!FindWindowW((const AB_W*)L"UComH",0);n++)Sleep(50);
 OutputDebugStringW((const AB_W*)L"ABPROBE: synthetic UCom window; unchanged supervisor startup\r\n");
}
