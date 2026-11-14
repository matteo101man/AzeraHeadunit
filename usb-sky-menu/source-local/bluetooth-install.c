/* Recovery-only replacement of the single OEM startup owner. Never launch,
 * terminate, or modify a live Bluetooth process. Originals remain embedded. */
#include "bluetooth-payload.h"
static const W*gm_bt_owner=L("\\DiskA\\application\\BT\\btNeoP.exe");
static const W*gm_bt_proxy=L("\\DiskA\\application\\BT\\ABH.dll");
static const W*gm_bt_backup=L("\\DiskA3\\GMarketRecovery\\btNeoP.original-v1.exe");
#include "redirected-startup.h"
static int gm_bt_known(void){return exactbytes(gm_bt_owner,gm_bt_original,sizeof gm_bt_original)||exactbytes(gm_bt_owner,gm_bt_derived,sizeof gm_bt_derived)||
 (gm_absent(gm_bt_owner)&&exactbytes(gm_bt_backup,gm_bt_original,sizeof gm_bt_original));}
static int gm_bt_restore(void){
 if(gm_redirect_active())return gm_redirect_restore();
 if(!oemquiet()||!gm_bt_known()){gm_result=L("Bluetooth restore refused: owner unknown or running. Preserve files and stay in CE recovery.");return 0;}
 if(!gm_write(gm_bt_owner,gm_bt_original,sizeof gm_bt_original)){
  gm_result=L("CRITICAL: factory Bluetooth owner restore failed. Keep power on and stay in CE recovery; use Repair/restore before restarting.");return 0;
 }
 /* An unknown proxy is preserved. The restored OEM imports HMI.dll directly. */
 if(exactbytes(gm_bt_proxy,gm_bt_proxy_data,sizeof gm_bt_proxy_data)&&oemquiet())DeleteFileW(gm_bt_proxy);
 return exactbytes(gm_bt_owner,gm_bt_original,sizeof gm_bt_original);
}
static int gm_bt_install(void){
 if(gm_relocate_mode||gm_redirect_active())return gm_redirect_stage();
 if(!oemquiet()||!gm_bt_known()||(!gm_absent(gm_bt_proxy)&&!exactbytes(gm_bt_proxy,gm_bt_proxy_data,sizeof gm_bt_proxy_data))){
  if(oemquiet())return gm_redirect_stage();
  gm_result=L("Bluetooth integration refused: owner/proxy unrecognized or running. Nothing in factory Bluetooth changed.");return 0;
 }
 if(!gm_absent(gm_bt_backup)&&!exactbytes(gm_bt_backup,gm_bt_original,sizeof gm_bt_original)){
  gm_result=L("Bluetooth original backup differs. Preserve it; integration stopped.");return 0;
 }
 if(!gm_write(gm_bt_backup,gm_bt_original,sizeof gm_bt_original))return 0;
 if(!gm_write(gm_bt_proxy,gm_bt_proxy_data,sizeof gm_bt_proxy_data)){
  if(!(gm_access_remount()&&gm_write(gm_bt_proxy,gm_bt_proxy_data,sizeof gm_bt_proxy_data)))return gm_access_mount_ok?gm_redirect_stage():0;
 }
 if(!gm_write_bt_owner(gm_bt_owner,gm_bt_derived,sizeof gm_bt_derived)){
  if(gm_access_remount()&&gm_write_bt_owner(gm_bt_owner,gm_bt_derived,sizeof gm_bt_derived))return 1;
  if(!gm_access_mount_ok)return 0;
  gm_diag_line(L("ROLLBACK: restoring original factory Bluetooth owner; first failure retained."));
  int restored=gm_bt_restore();
  if(restored)gm_result=L("Bluetooth integration stopped; original factory owner restored and verified. Homebrew hook not activated.");
  gm_diag_line(restored?L("ROLLBACK verified original owner."):L("ROLLBACK failed: stay in CE recovery."));
  return gm_redirect_stage();
 }
 return exactbytes(gm_bt_backup,gm_bt_original,sizeof gm_bt_original)&&
        exactbytes(gm_bt_owner,gm_bt_derived,sizeof gm_bt_derived)&&
        exactbytes(gm_bt_proxy,gm_bt_proxy_data,sizeof gm_bt_proxy_data);
}
