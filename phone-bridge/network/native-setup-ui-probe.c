#include "../ce/ce_abi.h"
extern HANDLE FindWindowW(LPCWSTR,LPCWSTR);
extern HANDLE GetForegroundWindow(void);
extern int SetForegroundWindow(HANDLE);
extern int SendMessageW(HANDLE,DWORD,DWORD,DWORD);
extern int CreateProcessW(LPCWSTR,WCHAR*,void*,void*,int,DWORD,void*,LPCWSTR,void*,void*);
extern int GetExitCodeProcess(HANDLE,DWORD*);
extern DWORD RegOpenKeyExW(HANDLE,LPCWSTR,DWORD,DWORD,HANDLE*);
extern DWORD RegCloseKey(HANDLE);
extern HANDLE CreateFileW(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
extern BOOL FlushFileBuffers(HANDLE);
extern BOOL MoveFileW(LPCWSTR,LPCWSTR);
static DWORD info[24]={0x55535a41,1},pi[4];static HANDLE app;
static DWORD present(LPCWSTR path){HANDLE key;DWORD r=RegOpenKeyExW((HANDLE)0x80000002u,path,0,0,&key);if(!r)RegCloseKey(key);return r;}
static DWORD read(DWORD field){return SendMessageW(app,0x8401,field,0);}
static int wait(DWORD value){DWORD start=GetTickCount();while(GetTickCount()-start<10000){if(read(2)==value&&!read(0))return 1;Sleep(30);}return 0;}
static void contact(int x1,int y1,int x2,int y2){DWORD start=GetTickCount();while(GetForegroundWindow()!=app&&GetTickCount()-start<2000){SetForegroundWindow(app);Sleep(30);}if(GetForegroundWindow()!=app)return;
 SendMessageW(app,0x201,1,((DWORD)y1<<16)|(DWORD)x1);SendMessageW(app,0x202,0,((DWORD)y2<<16)|(DWORD)x2);}
void CollectorEntry(void){HANDLE file;DWORD start,written,code;const WCHAR done[]={0xfeff,'P','A','S','S',' ','s','e','t','u','p',' ','U','I',' ','c','o','m','p','l','e','t','e'};
 LPCWSTR marker=W("Software\\AzeraNetworkSetup.v1"),leaf=W("Drivers\\USB\\LoadClients\\51966_16547_256\\255_65_1\\Default\\AzeraNetworkLab.v1");
 info[2]=CreateProcessW(W("\\DiskB\\AzeraNetworkSetup.exe"),0,0,0,0,0,0,0,0,pi);if(!info[2])goto done;
 start=GetTickCount();while(GetTickCount()-start<10000){app=FindWindowW(W("AzeraNetworkSetupWindow"),0);if(app)break;Sleep(30);}if(!app)goto done;info[3]=1;
 Sleep(2000);info[4]=read(2)==0&&present(marker)==2&&present(leaf)==2;
 SendMessageW(app,0x202,0,(260u<<16)|180u);contact(400,260,400,260);contact(180,260,580,260);Sleep(500);info[5]=read(2)==0;
 contact(180,260,180,260);info[6]=wait(1);info[7]=read(1);info[8]=present(marker)==0&&present(leaf)==0;if(!info[6]||info[7])goto done;
 Sleep(1500);contact(180,260,180,260);info[9]=wait(2);info[10]=read(1);
 contact(580,260,580,260);info[11]=wait(3);info[12]=read(1);info[13]=present(marker)==2&&present(leaf)==2;
 Sleep(1500);contact(400,360,400,360);info[14]=WaitForSingleObject((HANDLE)pi[0],5000)==0&&GetExitCodeProcess((HANDLE)pi[0],&code)&&code==0;app=0;
done:
 if(app){SendMessageW(app,0x10,0,0);WaitForSingleObject((HANDLE)pi[0],10000);}
 info[15]=present(W("Drivers\\AzeraNetworkSetupHost.v1"))==2;info[16]=GetLastError();
 if(pi[0])CloseHandle((HANDLE)pi[0]);if(pi[1])CloseHandle((HANDLE)pi[1]);
 file=CreateFileW(W("\\DiskB\\setup-ui-info.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,info,sizeof info,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 file=CreateFileW(W("\\DiskB\\setup-ui-result.tmp"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,done,sizeof done,&written,0);FlushFileBuffers(file);CloseHandle(file);MoveFileW(W("\\DiskB\\setup-ui-result.tmp"),W("\\DiskB\\result.txt"));}ExitThread(0);}
