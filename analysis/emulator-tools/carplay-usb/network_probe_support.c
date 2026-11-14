/* Private USB/NDIS integration probe support. No production autorun. */
#include "ce-config.c"
extern int ReadFile(CPNH,void*,uint32_t,uint32_t*,void*);
extern int DeleteFileW(const CPNW*);
extern int MoveFileW(const CPNW*,const CPNW*);
extern uint32_t RegDeleteKeyW(CPNH,const CPNW*);
static const CPNW*usb_lab_key=NW("Drivers\\USB\\LoadClients\\1452_4783_32766\\Default\\Default\\AzeraCarPlayLab");
static uint32_t usb_key_owned;
static int usb_command(uint32_t sequence,uint32_t command){CPNH f;uint32_t n,v[3]={0x43505541,sequence,command};int ok;
 f=CreateFileW(NW("\\DiskB\\usb-control.tmp"),0x40000000u,0,0,2,0x80,0);if(f==(CPNH)0xffffffffu)return 0;
 ok=WriteFile(f,v,sizeof v,&n,0)&&n==sizeof v&&FlushFileBuffers(f);CloseHandle(f);if(!ok)return 0;
 DeleteFileW(NW("\\DiskB\\usb-control.bin"));return MoveFileW(NW("\\DiskB\\usb-control.tmp"),NW("\\DiskB\\usb-control.bin"));
}
static int usb_load(const CPNW*path,void*out,uint32_t n){CPNH f;uint32_t got=0;int ok;
 f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(CPNH)0xffffffffu)return 0;
 ok=ReadFile(f,out,n,&got,0)&&got==n;CloseHandle(f);return ok;
}
static int usb_network_begin(CP_NET_SHARED*shared){CPNH k;uint32_t disp=0,start,ready[16];static const CPNW dll[]=L"\\DiskB\\AzeraCpUsbLab.dll";int ok;
 shared->epoch=1;shared->online=0;cpn_zero(shared->mac,6);
 if(cp_ce_config_enable(0x12af,0x7ffe))return 0;
 if(RegCreateKeyExW((CPNH)0x80000002u,usb_lab_key,0,0,0,0,0,&k,&disp))return 0;
 if(disp!=1){RegCloseKey(k);return 0;}usb_key_owned=1;
 ok=RegSetValueExW(k,NW("DLL"),0,1,dll,sizeof dll)==0&&RegFlushKey(k)==0;RegCloseKey(k);if(!ok||!usb_command(1,7))return 0;
 start=GetTickCount();while(GetTickCount()-start<30000){
  if(usb_load(NW("\\DiskB\\ncm-ip-ready.bin"),ready,sizeof ready)&&ready[0]==0x49505a41&&ready[1]==1&&ready[2]==0&&shared->online)return 1;Sleep(50);
 }return 0;
}
static void usb_network_end(uint32_t*info){CPNH f;uint32_t written,start,done[16]={0},detach[3]={0};static const CPNW stop[]=L"retire USB IO before disconnect";
 f=CreateFileW(NW("\\DiskB\\NCM-IP-STOP.marker"),0x40000000u,0,0,2,0x80,0);
 if(f!=(CPNH)0xffffffffu){WriteFile(f,stop,sizeof stop,&written,0);FlushFileBuffers(f);CloseHandle(f);}
 start=GetTickCount();while(GetTickCount()-start<10000){if(usb_load(NW("\\DiskB\\ncm-ip-done.bin"),done,sizeof done))break;Sleep(50);}
 info[28]=done[0]==0x49505a41&&done[1]==1&&!done[2]&&!done[3]&&done[4]>=2&&done[5]>=3&&done[8]==1&&!done[9]&&!done[10]&&!done[11]&&done[12]>=4;
 if(info[28]&&usb_command(4,2)){start=GetTickCount();while(GetTickCount()-start<5000){if(usb_load(NW("\\DiskB\\detach-info.bin"),detach,sizeof detach)&&detach[0]==0x44455a41&&detach[1]==1){info[29]=1;break;}Sleep(50);}}
 info[30]=cp_ce_config_restore(0x12af,0x7ffe)==0;
 if(usb_key_owned)info[31]=RegDeleteKeyW((CPNH)0x80000002u,usb_lab_key)==0;
}
