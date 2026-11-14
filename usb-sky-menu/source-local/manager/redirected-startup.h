#include "relocated-payload.h"
static const W*gm_redirect_root=L("\\DiskA3\\GMarketBT");
static const W*gm_redirect_launch=L("\\DiskA3\\GMarketBT\\AutoStartUp.exe");
static const W*gm_redirect_backup=L("\\DiskA3\\GMarketRecovery\\InitLaunch100.original.bin");
static W gm_redirect_saved[260];static U32 gm_redirect_saved_size;static int gm_redirect_ready;static U32 gm_redirect_attempted;
static int(*gm_reg_open)(H,const W*,U32,U32,H*);
static int(*gm_reg_query)(H,const W*,U32*,U32*,void*,U32*);
static int(*gm_reg_set)(H,const W*,U32,U32,const void*,U32);
static int(*gm_reg_flush)(H);static int(*gm_reg_close)(H);
static int gm_redirect_apis(void){H c=GetModuleHandleW(L("coredll.dll"));if(!c)return 0;
 gm_reg_open=(void*)GetProcAddressW(c,L("RegOpenKeyExW"));gm_reg_query=(void*)GetProcAddressW(c,L("RegQueryValueExW"));
 gm_reg_set=(void*)GetProcAddressW(c,L("RegSetValueExW"));gm_reg_flush=(void*)GetProcAddressW(c,L("RegFlushKey"));gm_reg_close=(void*)GetProcAddressW(c,L("RegCloseKey"));
 return gm_reg_open&&gm_reg_query&&gm_reg_set&&gm_reg_flush&&gm_reg_close;}
static int gm_redirect_read(W*text,U32*bytes){H key=0;U32 type=0,e;*bytes=520;
 if(!gm_redirect_apis())return 0;e=gm_reg_open((H)0x80000002u,L("Init"),0,0x20019,&key);if(e)return 0;
 e=gm_reg_query(key,L("Launch100"),0,&type,text,bytes);gm_reg_close(key);
 return !e&&type==1&&*bytes>=2&&*bytes<=520&&!(*bytes&1)&&!text[*bytes/2-1];}
static int gm_redirect_original(const W*s){return samefold(s,L("AutoStartUp.exe"))||samefold(s,L("\\Windows\\AutoStartUp.exe"));}
static int gm_redirect_active(void){W s[260];U32 n;return gm_redirect_read(s,&n)&&samefold(s,gm_redirect_launch);}
static int gm_redirect_load_backup(void){H h;U32 n=0,extra=0;unsigned char b;int ok;
 h=CreateFileW(gm_redirect_backup,0x80000000u,1,0,3,0x80,0);if(h==BAD)return 0;
 ok=ReadFile(h,gm_redirect_saved,520,&n,0)&&ReadFile(h,&b,1,&extra,0)&&!extra;CloseHandle(h);
 if(!ok||n<2||n>520||(n&1)||gm_redirect_saved[n/2-1]||!gm_redirect_original(gm_redirect_saved))return 0;
 gm_redirect_saved_size=n;return 1;}
static int gm_redirect_set_launch(const W*s,U32 size){H key=0;U32 e;W actual[260];U32 n;
 if(!gm_redirect_apis())return 0;e=gm_reg_open((H)0x80000002u,L("Init"),0,0xf003f,&key);
 if(e)return gm_diag_fail(L("open startup registry"),L("HKLM / Init / Launch100"),e);
 e=gm_reg_set(key,L("Launch100"),0,1,s,size);if(!e)e=gm_reg_flush(key);gm_reg_close(key);
 if(e)return gm_diag_fail(L("persist startup registry"),L("HKLM / Init / Launch100"),e);
 if(!gm_redirect_read(actual,&n)||n!=size||!samefold(actual,s))return gm_diag_fail(L("startup registry readback"),L("HKLM / Init / Launch100"),0x17);
 gm_diag_step(L("Startup registry verified"),s);return 1;}
static int gm_redirect_stage(void){W current[260],path[260];U32 bytes,i;
 gm_redirect_attempted=1;
 if(!oemquiet()||!gm_redirect_read(current,&bytes))return gm_diag_fail(L("relocation startup registry unavailable"),L("HKLM / Init / Launch100"),0x5);
 if(samefold(current,gm_redirect_launch)){if(!gm_redirect_load_backup())return gm_diag_fail(L("relocation original startup backup invalid"),gm_redirect_backup,0x17);}
 else {if(!gm_redirect_original(current))return gm_diag_fail(L("unknown startup value preserved"),L("HKLM / Init / Launch100"),0x17);
  gm_copy(gm_redirect_saved,current);gm_redirect_saved_size=bytes;
  if(!gm_absent(gm_redirect_backup)&&!exactbytes(gm_redirect_backup,(const unsigned char*)current,bytes))return gm_diag_fail(L("unknown startup backup preserved"),gm_redirect_backup,0x17);
  if(!gm_write(gm_redirect_backup,(const unsigned char*)current,bytes))return 0;
 }
 if(!exactbytes(L("\\DiskA\\Application\\systemCfg.xml"),gm_factory_config,sizeof gm_factory_config))return gm_diag_fail(L("factory configuration differs; relocation refused"),L("\\DiskA\\Application\\systemCfg.xml"),0x17);
 if(!exactbytes(L("\\DiskA\\Application\\UComH_New.exe"),gm_relocated_2,sizeof gm_relocated_2))return gm_diag_fail(L("factory controller differs; relocation refused"),L("\\DiskA\\Application\\UComH_New.exe"),0x17);
 if(!gm_absent(gm_bt_backup)&&!exactbytes(gm_bt_backup,gm_bt_original,sizeof gm_bt_original))return gm_diag_fail(L("unknown original owner backup preserved"),gm_bt_backup,0x17);
 if(!gm_directory(gm_redirect_root)||!gm_write(gm_bt_backup,gm_bt_original,sizeof gm_bt_original))return 0;
 for(i=0;i<sizeof gm_relocated_files/sizeof gm_relocated_files[0];i++){
  gm_copy(gm_copy(gm_copy(path,gm_redirect_root),L("\\")),gm_relocated_files[i].name);
  if(!gm_write(path,gm_relocated_files[i].data,gm_relocated_files[i].size))return 0;
 }
 for(i=0;i<sizeof gm_relocated_files/sizeof gm_relocated_files[0];i++){
  gm_copy(gm_copy(gm_copy(path,gm_redirect_root),L("\\")),gm_relocated_files[i].name);
  if(!gm_verify(path,gm_relocated_files[i].data,gm_relocated_files[i].size))return 0;
 }
 gm_redirect_ready=1;gm_diag_line(L("FALLBACK: relocated startup chain verified on DiskA3; registry activation deferred until hook verification"));return 1;
}
static int gm_redirect_activate(void){U32 n=0;if(!gm_redirect_ready)return 1;while(gm_redirect_launch[n])n++;
 if(!oemquiet())return 0;
 if(!gm_redirect_set_launch(gm_redirect_launch,(n+1)*2)){
  gm_diag_line(L("ROLLBACK: restoring original startup registry"));
  if(!gm_redirect_set_launch(gm_redirect_saved,gm_redirect_saved_size))gm_result=L("CRITICAL: startup registry rollback failed. Stay in CE recovery and read the saved report.");
  return 0;
 }
 gm_diag_line(L("Redirected startup ACTIVE: one controller -> one relocated supervisor -> one relocated owner; factory AV/navigation paths retained"));return 1;
}
static int gm_redirect_restore(void){
 if(!gm_redirect_active())return 0;if(!gm_redirect_load_backup()||!oemquiet())return 0;
 if(exactbytes(gm_bt_owner,gm_bt_original,sizeof gm_bt_original))return gm_redirect_set_launch(gm_redirect_saved,gm_redirect_saved_size);
 /* Retain a working stock Bluetooth chain if the protected OEM owner is absent
  * or damaged. Do not send boot back to a missing/unknown owner. */
 if(!gm_write(L("\\DiskA3\\GMarketBT\\btNeoP.exe"),gm_bt_original,sizeof gm_bt_original))return 0;
 gm_diag_line(L("Stock owner restored on DiskA3; redirect retained because DiskA owner is missing or unrecognized"));return 1;
}
