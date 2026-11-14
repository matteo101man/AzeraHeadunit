#include "maintenance/storage.c"
typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
extern H GetModuleHandleW(const W*);
extern U32 GetModuleFileNameW(H,W*,U32);
extern U32 RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int SetWindowTextW(H,const W*);
extern int GetMessageW(MSG*,H,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern int PostMessageW(H,U32,U32,U32);
extern void PostQuitMessage(int);
extern int DestroyWindow(H);
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern U32 WaitForSingleObject(H,U32);
extern H CreateMutexW(void*,int,const W*);
extern int ReleaseMutex(H);
extern int CopyFileW(const W*,const W*,int);
extern void ExitThread(U32);
static H gmm_window,gmm_status,gmm_thread,gmm_mutex;
static volatile U32 gmm_busy;static U32 gmm_last_ok;static W gmm_exe[260];
/* Self-copy is read back against both files; no self-embedding recursion. */
static int gmm_same_files(const W*a,const W*b){unsigned char other[4096];H x,y;U32 nx=0,ny=0,i,total=0;int ok=1;
 x=CreateFileW(a,0x80000000u,1,0,3,0x80,0);if(x==BAD)return 0;
 y=CreateFileW(b,0x80000000u,1,0,3,0x80,0);if(y==BAD){CloseHandle(x);return 0;}
 do{if(!ReadFile(x,gmm_buffer,4096,&nx,0)||!ReadFile(y,other,4096,&ny,0)||nx!=ny){ok=0;break;}
  for(i=0;i<nx;i++)if(gmm_buffer[i]!=other[i])ok=0;total+=nx;
  if(total>4194304u){ok=0;break;}
 }while(ok&&nx);
 if(!CloseHandle(x))ok=0;if(!CloseHandle(y))ok=0;return ok&&total;
}
static int gmm_save_manager(void){W stage[260];H h;int ok;
 if(gmm_equal(gmm_exe,gmm_internal))return 1;
 if(!gmm_directory(L("\\DiskA3"))||!gmm_directory(gmm_recovery))return 0;
 if(!gmm_absent(gmm_internal))return gmm_same_files(gmm_exe,gmm_internal);
 if(!gmm_new_name(gmm_internal,L(".pending-"),stage)||!CopyFileW(gmm_exe,stage,1))return 0;
 h=CreateFileW(stage,0x40000000u,0,0,3,0x80,0);if(h==BAD)return 0;
 ok=FlushFileBuffers(h);if(!CloseHandle(h))ok=0;
 if(!ok||!gmm_same_files(gmm_exe,stage)||!MoveFileW(stage,gmm_internal))return 0;
 return gmm_same_files(gmm_exe,gmm_internal);
}
static int gmm_report(U32 operation,int succeeded,U32 error){W path[260],text[500],*out;H file;U32 i,n,written=0;
 if(!gmm_directory(gmm_recovery)||!gmm_new_name(L("\\DiskA3\\GMarketReplacementRecovery-v1\\maintenance-"),L(""),path))return 0;
 out=text;*out++=0xfeff;out=gmm_copy(out,L("G Market replacement maintenance; factory startup takeover DISABLED\r\nOperation: "));
 *out++=(W)('0'+operation);out=gmm_copy(out,succeeded?L("\r\nOutcome: success\r\n"):L("\r\nOutcome: failed\r\n"));
 out=gmm_copy(out,gmm_result);out=gmm_copy(out,L("\r\nCE error: 0x"));
 for(i=0;i<8;i++)*out++=L("0123456789ABCDEF")[(error>>(28-i*4))&15];out=gmm_copy(out,L("\r\n"));n=(U32)(out-text)*2;
 file=CreateFileW(path,0x40000000u,0,0,1,0x80,0);if(file==BAD)return 0;
 i=WriteFile(file,text,n,&written,0)&&written==n;if(!FlushFileBuffers(file))i=0;if(!CloseHandle(file))i=0;return i;
}
static U32 gmm_worker(void*arg){U32 operation=(U32)arg,error;int ok=0;
 if(operation==101){if(!gmm_save_manager())gmm_result=L("Recovery manager copy failed or differs. Install refused.");else ok=gmm_install();}
 else if(operation==102)ok=gmm_quarantine();else if(operation==103)ok=gmm_uninstall();
 error=ok?0:GetLastError();if(!gmm_report(operation-100,ok,error)){ok=0;gmm_result=L("Maintenance/report failure. Startup remains unchanged; preserve files.");}
 gmm_last_ok=ok;
 PostMessageW(gmm_window,0x8403,0,0);return 0;
}
static int gmm_proc(H h,U32 m,U32 w,U32 l){
 if(m==0x8404)return w==0?gmm_busy:w==1?gmm_last_ok:0;
 if(m==0x111){U32 id=w&65535;if(id==104){SetWindowTextW(gmm_status,L("Activation locked: required hardware, navigation and car tests are incomplete."));return 0;}
  if(id==105){if(!gmm_busy)DestroyWindow(h);return 0;}
  if(id>=101&&id<=103&&!gmm_busy){gmm_busy=1;SetWindowTextW(gmm_status,L("Verifying files on worker. Please wait."));gmm_thread=CreateThread(0,0,gmm_worker,(void*)id,0,0);
   if(!gmm_thread){gmm_busy=0;SetWindowTextW(gmm_status,L("Worker creation failed; no files changed."));}}return 0;
 }
 if(m==0x8403){if(gmm_thread&&WaitForSingleObject(gmm_thread,0)!=0){PostMessageW(h,0x8403,0,0);return 0;}
  if(gmm_thread)CloseHandle(gmm_thread);gmm_thread=0;gmm_busy=0;SetWindowTextW(gmm_status,gmm_result);return 0;}
 if(m==0x10){if(!gmm_busy)DestroyWindow(h);return 0;}
 if(m==2){PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);
}
void CollectorEntry(void){WC c={0};MSG message={0};H instance;U32 i,n;const W*names[]={L("Stage / Repair"),L("Quarantine"),L("Uninstall"),L("Activate replacement"),L("Close")};
 gmm_mutex=CreateMutexW(0,0,L("GMarketReplacementRecovery-v1"));if(!gmm_mutex||WaitForSingleObject(gmm_mutex,0)!=0){if(gmm_mutex)CloseHandle(gmm_mutex);ExitThread(1);return;}
 n=GetModuleFileNameW(0,gmm_exe,260);if(!n||n>=260){CloseHandle(gmm_mutex);ExitThread(2);return;}
 instance=GetModuleHandleW(0);c.instance=instance;c.brush=(H)6;c.name=L("GMarketReplacementRecovery-v1");c.proc=(void*)gmm_proc;
 if(!RegisterClassW(&c)){CloseHandle(gmm_mutex);ExitThread(2);return;}
 gmm_window=CreateWindowExW(0,c.name,L("G Market replacement recovery"),0x90000000,8,8,740,440,0,0,instance,0);
 if(!gmm_window){CloseHandle(gmm_mutex);ExitThread(2);return;}
 CreateWindowExW(0,L("STATIC"),L("Standalone candidate maintenance - complete replacement NOT READY"),0x50000000,20,12,700,44,gmm_window,0,instance,0);
 for(i=0;i<5;i++)CreateWindowExW(0,L("BUTTON"),names[i],0x50000000,20+(i%3)*235,76+(i/3)*88,220,70,gmm_window,(H)(101+i),instance,0);
 gmm_status=CreateWindowExW(0,L("STATIC"),gmm_result,0x50000000,20,264,700,140,gmm_window,0,instance,0);
 while(GetMessageW(&message,0,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
 ReleaseMutex(gmm_mutex);CloseHandle(gmm_mutex);ExitThread(0);
}
