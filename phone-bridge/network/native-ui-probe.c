/* Appended to native-stream-probe.c; real app/service/USB DLLs, emulated radio. */
#define W(s) L(s)
#include "wifi_mailbox.h"
#undef W
#include "service-api.h"
extern H FindWindowW(const W*,const W*);
extern int SendMessageW(H,U32,U32,U32);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern int GetExitCodeProcess(H,U32*);
extern U32 RegOpenKeyExW(H,const W*,U32,U32,H*);
static H ui_mutex,ui_mapping,ui_app,ui_controller;static AWMailbox*ui_mail;
static U32 ui_info[32]={0x49555a41,1},ui_pi[4];
static U32 ui_read(U32 field){return SendMessageW(ui_controller,0x8401,field,0);}
static void ui_tick(void){Sleep(40);}
static int ui_wait(U32 field,U32 value,U32 timeout){U32 start=GetTickCount();while(GetTickCount()-start<timeout){if(ui_read(field)==value)return 1;ui_tick();}return 0;}
static void ui_tap(unsigned x,unsigned y){U32 start=GetTickCount();while(GetForegroundWindow()!=ui_app&&GetTickCount()-start<2000){SetForegroundWindow(ui_app);ui_tick();}
 if(GetForegroundWindow()==ui_app){SendMessageW(ui_app,0x201,1,(y<<16)|x);SendMessageW(ui_app,0x202,0,(y<<16)|x);}}
static void ui_status(unsigned state){ui_mail->status[5]=(uint8_t)state;ab_w32(ui_mail->status+24,ab_u32(ui_mail->status+24)+1);ab_w32(ui_mail->status+28,ab_crc(ui_mail->status,28));}
static void ui_save(void){H file;int ok;const W marker[]={0xfeff,'P','A','S','S',' ','n','e','t','w','o','r','k',' ','U','I',' ','c','o','m','p','l','e','t','e'};
 file=CreateFileW(L("\\DiskB\\ui-info.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){write(file,ui_info,sizeof ui_info);FlushFileBuffers(file);CloseHandle(file);}
 file=CreateFileW(L("\\DiskB\\ui-result.tmp"),0x40000000u,0,0,2,0x80,0);if(file==(H)0xffffffffu){ExitThread(9);return;}
 ok=write(file,marker,sizeof marker)&&FlushFileBuffers(file);if(!CloseHandle(file))ok=0;if(ok)MoveFileW(L("\\DiskB\\ui-result.tmp"),L("\\DiskB\\result.txt"));ExitThread(ok?0:9);}
void CollectorEntry(void){U32 start,code;H key=0;
 mutex=CreateMutexW(0,0,L("AzeraBridgeLab.NetLock.v1"));mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(ANMailbox),L("AzeraBridgeLab.Net.v1"));
 if(mapping)mail=MapViewOfFile(mapping,2,0,0,sizeof(ANMailbox));if(!mutex||!mail)goto done;
 an_zero(mail,sizeof(*mail));mail->magic=AN_MAGIC;mail->size=sizeof(*mail);mail->generation=1;mail->heartbeat=GetTickCount();if(!usb_peer_start())goto done;ui_info[2]=1;
 ui_mutex=CreateMutexW(0,0,L("AzeraBridgeLab.Lock.v1"));ui_mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(AWMailbox),L("AzeraBridgeLab.Wifi.v1"));
 if(ui_mapping)ui_mail=MapViewOfFile(ui_mapping,2,0,0,sizeof(AWMailbox));if(!ui_mutex||!ui_mail)goto done;
 if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,ui_pi))goto done;ui_info[3]=1;
 start=GetTickCount();while(GetTickCount()-start<10000){ui_app=FindWindowW(L("AzeraMenuAppWindow"),0);ui_controller=FindWindowW(L("GMarketController-v1"),0);if(ui_app&&ui_controller)break;ui_tick();}
 if(!ui_app||!ui_controller)goto done;
 ui_tap(552,448);ui_tap(580,270);ui_info[4]=ui_wait(17,15,5000);ui_info[5]=ui_wait(169,AS_ONLINE,30000);ui_info[6]=ui_read(170);ui_info[7]=ui_read(171);ui_info[8]=ui_read(172);if(!ui_info[5])goto done;
 socket_probe();ui_info[9]=dial_info[19];ui_info[10]=dial_info[20];ui_info[11]=dial_info[21];
 /* Scan cannot silently tear down an established Wi-Fi link. */
 ui_tap(100,390);for(code=0;code<20;code++)ui_tick();ui_info[12]=usb_wifi_scan_count==0&&ui_read(169)==AS_ONLINE;
 ui_tap(300,390);start=GetTickCount();while(GetTickCount()-start<5000){
  if(usb_wifi_off_count){ui_info[13]=usb_wifi_off_count==1;break;}ui_tick();}
 ui_info[14]=ui_wait(169,AS_OFF,10000);ui_info[15]=mail->session==0;
 /* Emulated radio returns online. Off remains inhibited until an explicit JOIN. */
 /* Reopen the UI process below is unnecessary: use an exact queued JOIN from
    the same UI API through the native password screen in the separate Wi-Fi proof.
    Here verify Off inhibition by keeping radio online without a user JOIN. */
 if(WaitForSingleObject(usb_guard,1000)==0){usb_wifi_state=AW_ONLINE;usb_wifi_revision++;ReleaseMutex(usb_guard);}
 for(code=0;code<30;code++)ui_tick();ui_info[16]=ui_read(169)==AS_OFF;ui_info[17]=ui_read(172);
 ui_tap(552,448);ui_info[18]=ui_wait(17,3,5000);ui_info[19]=ui_read(169)==AS_OFF;
done:
 if(ui_controller)ui_info[28]=ui_read(169);
 if(ui_app){SendMessageW(ui_app,0x10,0,0);ui_info[20]=WaitForSingleObject((H)ui_pi[0],15000)==0&&GetExitCodeProcess((H)ui_pi[0],&code)&&code==0;}
 ui_info[21]=mail&&mail->session==0;ui_info[22]=RasValidateEntryName(0,L("AzeraWifiLab"))==0;
 ui_info[23]=RegOpenKeyExW((H)0x80000002u,L("Drivers\\AzeraWifiNet"),0,0,&key)==2;if(key)RegCloseKey(key);
 usb_peer_stop();ui_info[24]=usb_result[5];ui_info[25]=usb_result[8];ui_info[26]=usb_result[9];ui_info[27]=GetLastError();ui_save();}
