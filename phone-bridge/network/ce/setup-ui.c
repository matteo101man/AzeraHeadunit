/* Explicit touchscreen setup tool. Opening it never changes registration. */
#include "../../ce/ce_abi.h"
extern DWORD RegCreateKeyExW(HANDLE,LPCWSTR,DWORD,WCHAR*,DWORD,DWORD,void*,HANDLE*,DWORD*);
extern DWORD RegSetValueExW(HANDLE,LPCWSTR,DWORD,DWORD,const void*,DWORD);
extern DWORD RegCloseKey(HANDLE);
extern DWORD RegDeleteKeyW(HANDLE,LPCWSTR);
extern HANDLE ActivateDeviceEx(LPCWSTR,const void*,DWORD,void*);
extern BOOL DeactivateDevice(HANDLE);
extern HANDLE CreateFileW(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern BOOL DeviceIoControl(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);
extern DWORD GetFileAttributesW(LPCWSTR);
extern HANDLE GetModuleHandleW(LPCWSTR);
extern DWORD RegisterClassW(const void*);
extern HANDLE CreateWindowExW(DWORD,LPCWSTR,LPCWSTR,DWORD,int,int,int,int,HANDLE,HANDLE,HANDLE,void*);
extern int DefWindowProcW(HANDLE,DWORD,DWORD,DWORD);
extern int DestroyWindow(HANDLE);
extern int GetMessageW(void*,HANDLE,DWORD,DWORD);
extern int TranslateMessage(const void*);
extern int DispatchMessageW(const void*);
extern void PostQuitMessage(int);
extern HANDLE BeginPaint(HANDLE,void*);
extern int EndPaint(HANDLE,const void*);
extern HANDLE CreateSolidBrush(DWORD);
extern int FillRect(HANDLE,const void*,HANDLE);
extern int DeleteObject(HANDLE);
extern HANDLE CreateFontIndirectW(const void*);
extern HANDLE SelectObject(HANDLE,HANDLE);
extern DWORD SetTextColor(HANDLE,DWORD);
extern int SetBkMode(HANDLE,int);
extern int DrawTextW(HANDLE,LPCWSTR,int,void*,DWORD);
extern DWORD SetTimer(HANDLE,DWORD,DWORD,void*);
extern int KillTimer(HANDLE,DWORD);
extern int InvalidateRect(HANDLE,const void*,int);
extern int ShowWindow(HANDLE,int);
extern int GetSystemMetrics(int);
extern HANDLE SetCapture(HANDLE);
extern int ReleaseCapture(void);
typedef struct{DWORD style;void*proc;int cls,win;HANDLE instance,icon,cursor,brush;LPCWSTR menu,name;} WC;
typedef struct{HANDLE hwnd;DWORD msg,wp,lp,time;int x,y;} MSG;
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{int height,width,escapement,orientation,weight;uint8_t italic,underline,strikeout,charset,outprecision,clipprecision,quality,pitch;WCHAR face[32];} FONT;
static HANDLE window,font,job;static DWORD mode,last_result,completed,closing,pressed,pressed_at;static int press_x,press_y;
static volatile int32_t job_result,job_finished;
static BOOL string(HANDLE key,LPCWSTR name,LPCWSTR value){DWORD n=0;while(value[n])n++;return !RegSetValueExW(key,name,0,1,value,(n+1)*2);}
static int append(WCHAR*path,DWORD base,LPCWSTR name){DWORD i;for(i=0;name[i]&&base+i<259;i++)path[base+i]=name[i];path[base+i]=0;return !name[i];}
static DWORD work(void*unused){HANDLE key=0,device=0,port=0;DWORD result=0,r,base,n,disposition,one=1,actual=0;WCHAR path[260];LPCWSTR registry=W("Drivers\\AzeraNetworkSetupHost.v1");(void)unused;
 n=GetModuleFileNameW(0,path,260);if(!n||n>=235){result=206;goto done;}base=n;while(base&&path[base-1]!='\\'&&path[base-1]!='/')base--;if(!base){result=3;goto done;}
 if(mode==1){LPCWSTR names[]={W("AzeraBridgeNet.dll"),W("AzeraNetwork.dll"),W("AzeraNetStream.dll")};unsigned i;
  for(i=0;i<3;i++){append(path,base,names[i]);r=GetFileAttributesW(path);if(r==0xffffffffu||(r&0x10)){result=2;goto done;}}}
 append(path,base,W("AzeraNetworkSetup.dll"));
 r=RegCreateKeyExW((HANDLE)0x80000002u,registry,0,0,0,0,0,&key,&disposition);if(r){result=r;goto done;}if(disposition!=1){RegCloseKey(key);key=0;result=183;goto done;}
 if(!string(key,W("Dll"),path)||!string(key,W("Prefix"),W("AZS"))||RegSetValueExW(key,W("Index"),0,4,&one,4)){result=13;goto release;}
 RegCloseKey(key);key=0;device=ActivateDeviceEx(registry,0,0,0);if(!device){result=GetLastError()?GetLastError():21;goto release;}
 port=CreateFileW(W("AZS1:"),0,0,0,3,0,0);if(port==(HANDLE)0xffffffffu){port=0;result=GetLastError()?GetLastError():21;goto release;}
 if(!DeviceIoControl(port,0x80002000u,&mode,4,&result,4,&actual,0)||actual!=4)result=GetLastError()?GetLastError():21;
release:
 if(key)RegCloseKey(key);if(port&&!CloseHandle(port)&&!result)result=GetLastError()?GetLastError():21;
 if(device){if(!DeactivateDevice(device)){if(!result)result=GetLastError()?GetLastError():21;goto done;}}
 r=RegDeleteKeyW((HANDLE)0x80000002u,registry);if(r&&!result)result=r;
done:InterlockedExchange(&job_result,(int32_t)result);InterlockedExchange(&job_finished,1);return 0;}
static void fill(HANDLE dc,int x,int y,int w,int h,DWORD color){RECT r={x,y,x+w,y+h};HANDLE brush=CreateSolidBrush(color);if(brush){FillRect(dc,&r,brush);DeleteObject(brush);}}
static void label(HANDLE dc,LPCWSTR text,int x,int y,int w,int h){RECT r={x,y,x+w,y+h};DrawTextW(dc,text,-1,&r,0x25);}
static LPCWSTR status(void){
 if(job)return closing?W("Finishing setup before closing..."):W("Applying the selected setup operation...");
 if(!completed)return W("Disconnect the bridge and close the headunit app first.");
 if(!last_result)return mode==1?W("Registration installed. Reconnect the bridge to test it."):W("Registration removed. Restart to unload any pinned driver.");
 if(last_result==170)return W("Bridge or headunit app is active. Disconnect and close it.");
 if(last_result==183)return W("A conflicting registration or setup record exists.");
 if(last_result==2)return W("A required file is missing. Restore the complete package.");
 if(last_result==13)return W("Setup record is incomplete. Removal may repair owned state.");
 return W("Setup could not finish. Keep this package for troubleshooting.");}
static void paint(HANDLE h){uint8_t ps[64];HANDLE dc=BeginPaint(h,ps),old=SelectObject(dc,font);WCHAR error[32];DWORD n,v;
 fill(dc,0,0,800,480,0xf7eee8);SetBkMode(dc,1);SetTextColor(dc,0x633d1d);
 label(dc,W("Network bridge setup"),30,30,740,60);label(dc,status(),30,104,740,72);
 if(last_result&&!job){WCHAR digits[12];n=0;v=last_result;do{digits[n++]=(WCHAR)('0'+v%10);v/=10;}while(v&&n<11);
  error[0]='C';error[1]='o';error[2]='d';error[3]='e';error[4]=' ';for(v=0;v<n;v++)error[5+v]=digits[n-v-1];error[5+n]=0;label(dc,error,30,174,740,30);}
 fill(dc,50,224,330,72,job?0xe3ddd7:0xfbffe3);fill(dc,420,224,330,72,job?0xe3ddd7:0xfbffe3);
 label(dc,W("Install registration"),50,224,330,72);label(dc,W("Remove registration"),420,224,330,72);
 fill(dc,235,326,330,72,0xfbffe3);label(dc,W("Close"),235,326,330,72);
 label(dc,W("Experimental package. Does not flash the car or ESP32."),30,422,740,32);
 SelectObject(dc,old);EndPaint(h,ps);}
static DWORD hit(int x,int y){if(y>=224&&y<296){if(x>=50&&x<380)return 1;if(x>=420&&x<750)return 2;}if(x>=235&&x<565&&y>=326&&y<398)return 3;return 0;}
static int proc(HANDLE h,DWORD m,DWORD w,DWORD l){int x=(int16_t)(l&65535),y=(int16_t)(l>>16);DWORD target;
 if(m==0x8401)return w==0?job!=0:w==1?last_result:w==2?completed:0;
 if(m==0xf){paint(h);return 0;}if(m==0x14)return 1;
 if(m==0x201){pressed=hit(x,y);pressed_at=GetTickCount();press_x=x;press_y=y;if(pressed)SetCapture(h);return 0;}
 if(m==0x1f||m==0x215){pressed=0;return 0;}
 if(m==0x202){target=pressed;pressed=0;ReleaseCapture();
  if(!target||target!=hit(x,y)||GetTickCount()-pressed_at>2500||x-press_x>16||press_x-x>16||y-press_y>16||press_y-y>16)return 0;
  if(target==3){if(job)closing=1;else DestroyWindow(h);}else if(!job&&!closing){mode=target;InterlockedExchange(&job_finished,0);job=CreateThread(0,0,work,0,0,0);if(!job){last_result=21;completed++;}}
  InvalidateRect(h,0,0);return 0;}
 if(m==0x113){if(job&&job_finished&&WaitForSingleObject(job,0)==0){if(CloseHandle(job)){job=0;last_result=(DWORD)job_result;completed++;InvalidateRect(h,0,0);if(closing)DestroyWindow(h);}}return 0;}
 if(m==0x10){if(job){closing=1;InvalidateRect(h,0,0);}else DestroyWindow(h);return 0;}
 if(m==2){KillTimer(h,1);if(font)DeleteObject(font);PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);}
void NetworkSetupEntry(void){HANDLE instance=GetModuleHandleW(0);WC wc={0};FONT f={0};MSG msg;unsigned i;int x=(GetSystemMetrics(0)-800)/2,y=(GetSystemMetrics(1)-480)/2;
 wc.proc=proc;wc.instance=instance;wc.name=W("AzeraNetworkSetupWindow");if(!RegisterClassW(&wc)){ExitThread(1);return;}
 f.height=-24;f.weight=400;for(i=0;W("Tahoma")[i];i++)f.face[i]=W("Tahoma")[i];font=CreateFontIndirectW(&f);
 window=CreateWindowExW(0,wc.name,W("Network bridge setup"),0x80000000u,x<0?0:x,y<0?0:y,800,480,0,0,instance,0);
 if(!window||!SetTimer(window,1,50,0)){if(window)DestroyWindow(window);ExitThread(1);return;}ShowWindow(window,5);
 while(GetMessageW(&msg,0,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}ExitThread(0);}
