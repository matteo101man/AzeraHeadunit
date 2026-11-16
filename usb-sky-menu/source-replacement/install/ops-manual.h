/* Manual install fallback: when Setup cannot finish, it prepares every file the
 * manual route needs and writes step-by-step instructions with copy-paste paths,
 * so the whole install can be done with the CE desktop file explorer (copy,
 * rename, delete only; nothing needs a text editor). */
#ifndef GM_INSTALL_OPS_MANUAL_H
#define GM_INSTALL_OPS_MANUAL_H
#include "ops-startup.h"
#define OP_MAN_CFG_GM   L"\\DiskA3\\GMarketRecovery\\systemCfg.gmarket.xml"
#define OP_MAN_WRITABLE L"\\DiskA3\\GMarketRecovery\\writable.cgf"
#define OP_MAN_FILE     L"\\DiskA3\\GMarketRecovery\\MANUAL-INSTALL.txt"
#define OP_MAN_USB      L"\\DiskB\\GMarketSetup-MANUAL.txt"

/* Short form for the screen (700x480); the file has the full text. */
static const char op_manual_screen[]=
 "1  Copy every file from  \\DiskB\\GMarketSetup\n"
 "   into  \\DiskA3\\GMarket   (make the folder if missing)\n"
 "2  Copy  \\DiskA3\\GMarketRecovery\\writable.cgf  into  \\DiskA3\n"
 "   then restart the head unit\n"
 "3  In  \\DiskA\\Application  rename  systemCfg.xml  to  systemCfg.factory.xml\n"
 "4  Copy  \\DiskA3\\GMarketRecovery\\systemCfg.gmarket.xml\n"
 "   into  \\DiskA\\Application  and rename it  systemCfg.xml\n"
 "5  Delete  \\DiskA3\\writable.cgf  and restart\n"
 "Undo: same as 2-5 with  systemCfg.original.xml.   Full text: \\DiskB\\GMarketSetup-MANUAL.txt";

static const char op_manual_file[]=
 "G MARKET - MANUAL INSTALL\r\n"
 "=========================\r\n"
 "Setup could not finish by itself. Everything can be done by hand with the CE\r\n"
 "desktop file explorer (copy, paste, rename, delete). Paths below can be typed or\r\n"
 "pasted into the explorer's address bar. Setup already prepared the files used here\r\n"
 "in \\DiskA3\\GMarketRecovery.\r\n"
 "\r\n"
 "1. Copy the program files\r\n"
 "   From:  \\DiskB\\GMarketSetup\r\n"
 "   To:    \\DiskA3\\GMarket          (create the folder if it does not exist)\r\n"
 "   Files: GMarket.exe  GMarketBoot.exe  GMarketSetup.exe  AzeraIPhoneVideo.exe\r\n"
 "          AzeraMusic.exe  AzeraIPhone.dll  manifest.txt\r\n"
 "\r\n"
 "2. Unlock the factory drive for one restart\r\n"
 "   Copy:  \\DiskA3\\GMarketRecovery\\writable.cgf\r\n"
 "   To:    \\DiskA3\r\n"
 "   Then restart the head unit (car off, wait a minute, car on).\r\n"
 "\r\n"
 "3. Keep the factory start list\r\n"
 "   In \\DiskA\\Application rename  systemCfg.xml  to  systemCfg.factory.xml\r\n"
 "   (an exact copy is also in \\DiskA3\\GMarketRecovery\\systemCfg.original.xml)\r\n"
 "\r\n"
 "4. Make G Market start instead of HGaMedia\r\n"
 "   Copy:  \\DiskA3\\GMarketRecovery\\systemCfg.gmarket.xml\r\n"
 "   To:    \\DiskA\\Application\r\n"
 "   Rename it there to  systemCfg.xml\r\n"
 "   (it is the factory file with one change:\r\n"
 "    PATH_Av=\"\\DiskA3\\GMarket\\GMarketBoot.exe\")\r\n"
 "\r\n"
 "5. Lock the drive again and start G Market\r\n"
 "   Delete \\DiskA3\\writable.cgf, then restart the head unit.\r\n"
 "\r\n"
 "IF STEP 3 OR 4 IS REFUSED (drive still read-only)\r\n"
 "   Check that \\DiskA3\\writable.cgf exists and that you restarted after step 2.\r\n"
 "   Nothing else has changed; the factory software still starts normally.\r\n"
 "\r\n"
 "UNDO (factory HGaMedia back)\r\n"
 "   Do step 2, then in \\DiskA\\Application delete systemCfg.xml, copy\r\n"
 "   \\DiskA3\\GMarketRecovery\\systemCfg.original.xml there and rename it\r\n"
 "   systemCfg.xml, then step 5. Quick temporary undo: an empty file named\r\n"
 "   AZERA-RESTORE-FACTORY.txt on the USB stick starts HGaMedia instead.\r\n"
 "\r\n"
 "IPHONE USB DRIVER BY HAND\r\n"
 "   Copy \\DiskA3\\GMarketRecovery\\AzeraIPhone-backup\\AzeraIPhone.dll\r\n"
 "   (or \\DiskB\\GMarketSetup\\AzeraIPhone-backup\\AzeraIPhone.dll)\r\n"
 "   into \\DiskA3\\GMarket (unplug the iPhone first), then restart.\r\n";

/* Prepare the files the manual steps use and write the instructions.
 * Returns 1 if the instructions were written somewhere. */
static int op_manual_prepare(void){W p[300],usb[300];int n,ok=0;
 ia_mkdir(ia_path(p,IA_RECOVERY,0));
 n=op_cfg_read();
 if(n>0&&sc_state(op_cfg,n)==SC_FACTORY){int len;
  if(ia_absent(ia_path(p,OP_CFGBACKUP,0)))ia_write_verified(p,op_cfg,(U32)n);
  len=sc_with_value(op_cfg,n,SC_GMARKET_VALUE,op_new,sizeof op_new);
  if(len>0)ia_write_verified(ia_path(p,OP_MAN_CFG_GM,0),op_new,(U32)len);}
 else{ /* systemCfg unreadable here: build the G Market copy from the saved factory original */
  static char b[4096];int m=ia_read_small(ia_path(p,OP_CFGBACKUP,0),b,sizeof b),len;
  if(m>0&&sc_state(b,m)==SC_FACTORY&&(len=sc_with_value(b,m,SC_GMARKET_VALUE,op_new,sizeof op_new))>0)ia_write_verified(ia_path(p,OP_MAN_CFG_GM,0),op_new,(U32)len);}
 ia_write_verified(ia_path(p,OP_MAN_WRITABLE,0),"G Market setup\r\n",16);
 if(ia_write_verified(ia_path(p,OP_MAN_FILE,0),op_manual_file,sizeof op_manual_file-1))ok=1;
 if(ia_isdir(ia_path(usb,IA_USB,0))&&ia_write_verified(ia_path(p,OP_MAN_USB,0),op_manual_file,sizeof op_manual_file-1))ok=1;
 return ok;}
#endif
