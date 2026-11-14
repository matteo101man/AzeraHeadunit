#include "app-control.c"
#include "service-state.c"
#include "ce-service-bus.c"
#include "host-config.c"
#include "host-binding.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H CreateEventW(void*,int,int,const W*);extern U32 GetLastError(void);extern int EventModify(H,U32);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);extern int GetExitCodeProcess(H,U32*);extern H OpenProcess(U32,int,U32);
extern H FindWindowW(const W*,const W*);extern U32 GetWindowThreadProcessId(H,U32*);extern int SendMessageW(H,U32,U32,U32);extern int SetForegroundWindow(H);extern H GetForegroundWindow(void);
extern U32 GetTickCount(void);extern void Sleep(U32);extern void ExitThread(U32);extern U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int ReadFile(H,void*,U32,U32*,void*);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);
extern int RegCreateKeyExW(H,const W*,U32,W*,U32,U32,void*,H*,U32*);extern int RegOpenKeyExW(H,const W*,U32,U32,H*);extern int RegSetValueExW(H,const W*,U32,U32,const uint8_t*,U32);extern int RegFlushKey(H);extern int RegCloseKey(H);extern int RegDeleteKeyW(H,const W*);
static U32 info[32]={0x48535a41,1},backend_pi[4],host_pi[4],first_session,second_session;static H app,controller,ui_process;static uint8_t copy_buffer[1280];static U32 test_owns_key,host_requested;
static int write_file(const W*path,const void*p,U32 bytes){H f;U32 n=0;int r;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;r=WriteFile(f,p,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);return CloseHandle(f)&&r;}
static int launch(const W*path,U32*pi){return CreateProcessW(path,0,0,0,0,0,0,0,0,pi);}
static int joined(U32*pi,U32 expected){U32 code=259;int ok=WaitForSingleObject((H)pi[0],12000)==0&&GetExitCodeProcess((H)pi[0],&code)&&code==expected;if(!CloseHandle((H)pi[0]))ok=0;if(!CloseHandle((H)pi[1]))ok=0;pi[0]=pi[1]=0;return ok;}
static int run(const W*path,U32 expected){U32 pi[4]={0};return launch(path,pi)&&joined(pi,expected);}
static int snapshot(U32 capable,U32 trusted,U32*session){CP_CE_SERVICE_BUS b={0};U32 at=GetTickCount(),r;int ok=0;
 while(GetTickCount()-at<14000){r=cp_ce_service_join(&b,GetTickCount());if(!r){r=cp_ce_service_enter(&b,GetTickCount());if(!r){ok=b.shared->policy.capable==capable&&b.shared->policy.trusted==trusted;if(ok){CP_CE_HOST_BINDING binding={0};CP_HOST_CONFIG config={0};U32 br=cp_ce_host_binding_read(&binding,b.session,&config),i;ok=br==(capable?CP_APP_OK:CP_APP_NOT_READY);if(ok&&capable){const W*expected=L("\\DiskB\\private-identity");for(i=0;i<220;i++){if(config.store_directory[i]!=expected[i]){ok=0;break;}if(!expected[i])break;}}if(ok){info[19]|=capable?2:1;if(cp_ce_host_binding_read(&binding,b.session^0x80000000u,&config)==CP_APP_STALE)info[19]|=4;else ok=0;}while(cp_ce_host_binding_close(&binding))Sleep(20);}if(ok&&session)*session=b.session;while(cp_ce_service_leave(&b))Sleep(20);}}while(cp_ce_service_close(&b))Sleep(20);if(ok)return 1;Sleep(40);}return 0;}
static int service_gone(void){H mutex;U32 r,at=GetTickCount();while(GetTickCount()-at<14000){mutex=CreateMutexW(0,0,CP_HOST_MUTEX);if(!mutex)return 0;r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){ReleaseMutex(mutex);CloseHandle(mutex);return r==0;}CloseHandle(mutex);Sleep(40);}return 0;}
static int stop_host(void){int r=run(L("\\DiskB\\AzeraCarPlayStop.exe"),0)&&service_gone();if(host_pi[0])r=joined(host_pi,0)&&r;return r;}
static int start_host(U32 capable,U32 trusted,U32*session){H event;U32 at=GetTickCount(),existed;int started=0;if(!launch(L("\\DiskB\\AzeraCarPlayService.exe"),host_pi))return 0;host_requested=1;while(GetTickCount()-at<14000){event=CreateEventW(0,1,0,CP_HOST_STARTED);existed=GetLastError();if(event){started=existed==183&&WaitForSingleObject(event,0)==0;CloseHandle(event);if(started)break;}Sleep(40);}return started&&snapshot(capable,trusted,session);}
static int get_ui(void){U32 at=GetTickCount(),pid=0;while(GetTickCount()-at<14000){app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;Sleep(40);}if(!app||!controller||!GetWindowThreadProcessId(app,&pid)||!pid)return 0;ui_process=OpenProcess(0x100000u,0,pid);return ui_process!=0;}
static int close_ui(void){U32 code=259;int r;if(!ui_process)return 1;SendMessageW(app,0x10,0,0);r=WaitForSingleObject(ui_process,7000)==0&&GetExitCodeProcess(ui_process,&code)&&code==0;r=CloseHandle(ui_process)&&r;ui_process=app=controller=0;return r;}
static int tap(U32 x,U32 y){U32 at=GetTickCount();while(GetForegroundWindow()!=app&&GetTickCount()-at<2000){SetForegroundWindow(app);Sleep(20);}if(GetForegroundWindow()!=app)return 0;SendMessageW(app,0x201,1,(y<<16)|x);SendMessageW(app,0x202,0,(y<<16)|x);return 1;}
static int ui_wait(U32 field,U32 value,U32 timeout){U32 at=GetTickCount();while(GetTickCount()-at<timeout){if((U32)SendMessageW(controller,0x8401,field,0)==value)return 1;Sleep(25);}return 0;}
static int configure(U32 version,const W*dir){H mutex=0,key=0;U32 r,disposition=0,one=1,flags=3,n=0;int ok=0;mutex=CreateMutexW(0,0,CP_HOST_MUTEX);if(!mutex)return 0;r=WaitForSingleObject(mutex,0);if(r)return CloseHandle(mutex)&&0;
 if(!RegCreateKeyExW((H)0x80000002u,CP_HOST_KEY,0,0,0,0,0,&key,&disposition)){test_owns_key=1;while(dir[n])n++;ok=!RegSetValueExW(key,L("Version"),0,4,(uint8_t*)&version,4)&&!RegSetValueExW(key,L("Enabled"),0,4,(uint8_t*)&one,4)&&!RegSetValueExW(key,L("BackendFlags"),0,4,(uint8_t*)&flags,4)&&!RegSetValueExW(key,L("StoreDirectory"),0,1,(const uint8_t*)dir,(n+1)*2)&&!RegFlushKey(key);if(RegCloseKey(key))ok=0;}if(!ReleaseMutex(mutex))ok=0;if(!CloseHandle(mutex))ok=0;return ok;}
static int seed_file(const W*from,const W*to,int corrupt){H f;U32 n=0;int r;f=CreateFileW(from,0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu)return 0;r=ReadFile(f,copy_buffer,1280,&n,0)&&n==1280;r=CloseHandle(f)&&r;if(!r)return 0;if(corrupt)copy_buffer[0]^=1;return write_file(to,copy_buffer,1280);}
static int seed(int corrupt){return seed_file(L("\\DiskB\\seed-a.bin"),L("\\DiskB\\private-identity\\carplay-a.db"),corrupt)&&seed_file(L("\\DiskB\\seed-b.bin"),L("\\DiskB\\private-identity\\carplay-b.db"),0);}
void CollectorEntry(void){H key=0;U32 session=0,at,marker=1;static const W done[]=L"\xfeffservice host startup probe complete";
 if(RegOpenKeyExW((H)0x80000002u,CP_HOST_KEY,0,0,&key)!=2)goto finish;
 if(!run(L("\\DiskB\\AzeraCarPlayStop.exe"),5))goto finish;{H event=CreateEventW(0,1,0,CP_HOST_STOP);U32 existed=GetLastError();if(!event||existed==183||!CloseHandle(event))goto finish;}info[2]=1;
 host_requested=1;if(!run(L("\\DiskB\\AzeraHeadunitStart.exe"),0)||!get_ui()||!snapshot(0,0,&first_session))goto finish;info[3]=1;info[16]=first_session;
 if(!run(L("\\DiskB\\AzeraCarPlayService.exe"),3)||!snapshot(0,0,&session)||session!=first_session)goto finish;info[4]=1;
 if(!close_ui()||!snapshot(0,0,&session)||session!=first_session||!run(L("\\DiskB\\AzeraHeadunitStart.exe"),0)||!get_ui()||!snapshot(0,0,&session)||session!=first_session)goto finish;info[5]=1;
 if(!stop_host())goto finish;info[6]=1;
 if(!configure(1,L("\\DiskB\\empty-private"))||!start_host(0,0,&session)||GetFileAttributesW(L("\\DiskB\\empty-private\\carplay-a.db"))!=0xffffffffu||GetFileAttributesW(L("\\DiskB\\empty-private\\carplay-b.db"))!=0xffffffffu||!stop_host())goto finish;info[7]=1;
 if(!seed(0)||!configure(1,L("\\DiskB\\private-identity"))||!start_host(1,1,&second_session)||second_session==first_session)goto finish;info[8]=1;info[17]=second_session;
 if(!tap(400,448)||!ui_wait(17,2,3000)||!tap(585,273)||!ui_wait(17,20,3000)||!ui_wait(241,1,5000)||!ui_wait(245,1,5000)||!tap(210,330))goto finish;
 at=GetTickCount();while(!(info[18]=(U32)SendMessageW(controller,0x8401,244,0))&&GetTickCount()-at<6000)Sleep(25);if(!info[18])goto finish;info[9]=1;
 if(!launch(L("\\DiskB\\CeServiceBackendProbe.exe"),backend_pi)||!ui_wait(243,4,6000)||!write_file(L("\\DiskB\\service-backend-release.bin"),&marker,4)||!joined(backend_pi,0)||!ui_wait(243,1,6000)||!ui_wait(241,1,5000)||!stop_host())goto finish;info[10]=1;
 if(!configure(2,L("\\DiskB\\private-identity"))||!start_host(0,0,&session)||!stop_host())goto finish;info[11]=1;
 if(!configure(1,L("\\DiskB\\private-identity"))||!seed(1)||!start_host(0,0,&session)||!stop_host())goto finish;info[12]=1;
 if(!seed(0))goto finish;info[13]=1;
finish:
 if(backend_pi[0]){write_file(L("\\DiskB\\service-backend-release.bin"),&marker,4);joined(backend_pi,0);}close_ui();
 if(host_requested){U32 pi[4]={0};if(launch(L("\\DiskB\\AzeraCarPlayStop.exe"),pi))joined(pi,0);service_gone();if(host_pi[0])joined(host_pi,0);}if(key)RegCloseKey(key);
 if(test_owns_key){if(!RegDeleteKeyW((H)0x80000002u,CP_HOST_KEY)&&RegOpenKeyExW((H)0x80000002u,CP_HOST_KEY,0,0,&key)==2)info[14]=1;}
 info[15]=!ui_process&&!backend_pi[0]&&!host_pi[0];for(marker=0;marker<1280;marker++)copy_buffer[marker]=0;write_file(L("\\DiskB\\host-test-info.bin"),info,sizeof info);write_file(L("\\DiskB\\host-test-result.txt"),done,sizeof done);ExitThread(0);
}
