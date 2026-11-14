/* Explicit synthetic USB connect; original HCD/USBD enumeration observer. */
#include "ce-config.c"
typedef uint32_t U32;typedef CPW W;typedef CPH H;
#define L(s) ((const W*)L##s)
extern U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int DeleteFileW(const W*);
extern int MoveFileW(const W*,const W*);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern void ExitThread(U32);
extern int RegDeleteKeyW(H,const W*);
static volatile U32 result[24]={0x45555a41u,1};static U32 attached[32];
static const W *driver=L("Drivers\\USB\\LoadClients\\1452_4783_32766\\Default\\Default\\AzeraCarPlayLab");
static int command(U32 sequence,U32 verb){H f;U32 got,values[3]={0x43505541u,sequence,verb};int ok;
 f=CreateFileW(L("\\DiskB\\usb-control.tmp"),0x40000000u,0,0,2,0x80,0);if(f==(H)(uintptr_t)0xffffffffu)return 0;
 ok=WriteFile(f,values,sizeof values,&got,0)&&got==sizeof values&&FlushFileBuffers(f);CloseHandle(f);if(!ok)return 0;
 DeleteFileW(L("\\DiskB\\usb-control.bin"));return MoveFileW(L("\\DiskB\\usb-control.tmp"),L("\\DiskB\\usb-control.bin"));
}
static int load(const W*name,void*bytes,U32 size){H f;U32 got=0;int ok;f=CreateFileW(name,0x80000000u,1,0,3,0,0);if(f==(H)(uintptr_t)0xffffffffu)return 0;ok=ReadFile(f,bytes,size,&got,0)&&got==size;CloseHandle(f);return ok;}
static void finish(void){H f;U32 n,i,copy[24];const W done[]=L"\xfeffnative HCD probe complete - Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)";
 for(i=0;i<24;i++)copy[i]=result[i];
 f=CreateFileW(L("\\DiskB\\enum-info.bin"),0x40000000u,0,0,2,0x80,0);if(f==(H)(uintptr_t)0xffffffffu)return;
 if(!WriteFile(f,copy,sizeof copy,&n,0)||n!=sizeof copy||!FlushFileBuffers(f)){CloseHandle(f);return;}CloseHandle(f);
 f=CreateFileW(L("\\DiskB\\enum-result.txt"),0x40000000u,0,0,2,0x80,0);if(f==(H)(uintptr_t)0xffffffffu)return;WriteFile(f,done,sizeof done,&n,0);FlushFileBuffers(f);CloseHandle(f);
}
void CollectorEntry(void){H key=0;U32 disposition,start,detach[3]={0},reset,bulk,iap,csm,receiver,bulk_values[24]={0},link_values[32]={0};const W path[]=L"\\DiskB\\AzeraCpUsbLab.dll";int installed=0;
 if(GetFileAttributesW(L("\\DiskB\\AZERA-HCD-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 result[2]=cp_ce_config_enable(0x12af,0x7ffe)==0;if(!result[2])goto done;
 if(RegCreateKeyExW((H)(uintptr_t)0x80000002u,driver,0,0,0,0,0,&key,&disposition))goto done;
 result[3]=RegSetValueExW(key,L("DLL"),0,1,path,sizeof path)==0&&RegFlushKey(key)==0;installed=1;RegCloseKey(key);key=0;if(!result[3])goto done;
 reset=GetFileAttributesW(L("\\DiskB\\EXPOSE-RESET.marker"))!=0xffffffffu;result[13]=reset;bulk=GetFileAttributesW(L("\\DiskB\\BULK-LOOPBACK.marker"))!=0xffffffffu;
 receiver=GetFileAttributesW(L("\\DiskB\\RECEIVER-LINK.marker"))!=0xffffffffu;
 csm=GetFileAttributesW(L("\\DiskB\\CSM-LINK.marker"))!=0xffffffffu;
 iap=GetFileAttributesW(L("\\DiskB\\IAP-LINK.marker"))!=0xffffffffu;
 result[4]=command(1,iap?10:GetFileAttributesW(L("\\DiskB\\NCM-LOOPBACK.marker"))!=0xffffffffu?5:bulk?4:reset?1:3);if(!result[4])goto done;start=GetTickCount();
 while((U32)(GetTickCount()-start)<30000){if(load(L("\\DiskB\\attach-info.bin"),attached,sizeof attached)&&attached[8]==6&&attached[10]==6&&(!reset||attached[2]>=2))break;Sleep(100);}
 result[5]=attached[0]==0x41545a41u&&attached[2]&&attached[8]==6&&attached[10]==6&&attached[11]==4&&attached[13]==1&&attached[14]==0&&attached[15]==2&&attached[16]==255&&attached[17]==254&&attached[18]==2&&attached[20]==1&&attached[21]==1;
 result[10]=attached[8];result[11]=attached[10];result[12]=attached[21];
 result[14]=!reset||(attached[2]>=2&&attached[23]&&attached[24]&&attached[25]&&attached[26]&&attached[27]!=6&&attached[28]);
 if(receiver){start=GetTickCount();while((U32)(GetTickCount()-start)<40000){if(load(L("\\DiskB\\receiver-info.bin"),link_values,sizeof link_values))break;Sleep(100);}
  result[15]=link_values[0]==0x52555a41u&&link_values[3]==1&&link_values[4]==1&&link_values[15]==1&&link_values[16]==1&&link_values[17]==1&&link_values[18]==1&&link_values[19]==1&&link_values[20]==0&&link_values[21]==0&&link_values[22]==1&&link_values[27]==0&&link_values[30]==1&&link_values[31]==1;
  if(!link_values[2])result[15]=result[15]&&link_values[9]==0&&link_values[24]==1;
  else result[15]=result[15]&&link_values[9]==4&&link_values[24]==0;
 }
 else if(csm){start=GetTickCount();while((U32)(GetTickCount()-start)<40000){if(load(L("\\DiskB\\csm-usb-info.bin"),link_values,sizeof link_values))break;Sleep(100);}
  result[15]=link_values[0]==0x33555a41u&&link_values[9]==1&&link_values[10]==1&&link_values[11]==2&&link_values[13]==3&&link_values[16]==3&&link_values[21]==1&&link_values[22]==1&&link_values[23]==1&&link_values[24]==0&&link_values[25]==0&&link_values[26]==0&&link_values[31]==1;
 }
 else if(iap){start=GetTickCount();while((U32)(GetTickCount()-start)<40000){if(load(L("\\DiskB\\iap-usb-info.bin"),link_values,sizeof link_values))break;Sleep(100);}
  result[15]=link_values[0]==0x32555a41u&&link_values[4]==1&&link_values[5]==10&&link_values[6]==7414&&link_values[10]==1&&link_values[11]==1&&link_values[12]==1&&link_values[13]==0&&link_values[14]==0&&link_values[22]==1&&link_values[24]==0&&link_values[31]==0;
 }
 else if(bulk){start=GetTickCount();while((U32)(GetTickCount()-start)<30000){if(load(L("\\DiskB\\bulk-info.bin"),bulk_values,sizeof bulk_values)&&bulk_values[16])break;Sleep(100);}
  result[15]=bulk_values[0]==0x42555a41u&&bulk_values[2]==0&&bulk_values[3]==0&&bulk_values[4]==0&&bulk_values[5]==12&&bulk_values[12]==0&&bulk_values[17]==5&&bulk_values[18]==1&&bulk_values[19]==0&&bulk_values[22]==1;
  if(GetFileAttributesW(L("\\DiskB\\NCM-LOOPBACK.marker"))!=0xffffffffu){
   load(L("\\DiskB\\link-info.bin"),link_values,sizeof link_values);
   result[15]=result[15]&&bulk_values[13]==8&&bulk_values[15]==1&&bulk_values[21]==1&&link_values[0]==0x4c4e5a41u&&link_values[2]==0&&link_values[11]==0&&link_values[12]==0&&link_values[13]==1&&link_values[14]==1&&link_values[17]==1&&link_values[18]==0&&link_values[19]==5&&link_values[20]==1&&link_values[21]==0&&link_values[22]==0&&link_values[23]==3&&link_values[24]>0&&link_values[26]==1;
  }
 }
 result[6]=command(2,2);start=GetTickCount();while((U32)(GetTickCount()-start)<5000){if(load(L("\\DiskB\\detach-info.bin"),detach,sizeof detach)&&detach[0]==0x44455a41u&&detach[1]==1&&detach[2]>=(reset?2u:1u)){result[7]=1;break;}Sleep(100);}
done:
 if(key){RegCloseKey(key);key=0;}
 result[8]=cp_ce_config_restore(0x12af,0x7ffe)==0;
 if(installed){RegOpenKeyExW((H)(uintptr_t)0x80000002u,driver,0,0,&key);if(key){RegDeleteValueW(key,L("DLL"));RegCloseKey(key);}result[9]=RegDeleteKeyW((H)(uintptr_t)0x80000002u,driver)==0;}
 finish();ExitThread(0);
}
