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
 "2  Make the folder  \\DiskA3\\Isv  if it is missing\n"
 "3  Copy  \\DiskA3\\GMarket\\GMarketBoot.exe  into  \\DiskA3\\Isv\n"
 "4  In  \\DiskA3\\Isv  rename it to  MatWindowsCE_ha.exe\n"
 "5  Delete  \\DiskA3\\GMarket\\factory-mode.txt  if it exists, then restart\n"
 "Undo: delete  \\DiskA3\\Isv\\MatWindowsCE_ha.exe.   Full text: \\DiskB\\GMarketSetup-MANUAL.txt";

static const char op_manual_file[]=
 "G MARKET - MANUAL INSTALL\r\n"
 "=========================\r\n"
 "Setup could not finish by itself. Everything can be done by hand with the CE\r\n"
 "desktop file explorer (copy, paste, rename, delete). Paths below can be typed or\r\n"
 "pasted into the explorer's address bar.\r\n"
 "\r\n"
 "HOW G MARKET STARTS\r\n"
 "   The factory start list (\\DiskA\\Application\\systemCfg.xml) already names an\r\n"
 "   extra program, \\DiskA3\\Isv\\MatWindowsCE_ha.exe, that the factory software\r\n"
 "   starts at every boot. That file does not exist on a factory unit. A copy of\r\n"
 "   GMarketBoot.exe under that name closes the factory media screen and starts\r\n"
 "   G Market instead. Nothing on \\DiskA is changed.\r\n"
 "\r\n"
 "1. Copy the program files\r\n"
 "   From:  \\DiskB\\GMarketSetup\r\n"
 "   To:    \\DiskA3\\GMarket          (create the folder if it does not exist)\r\n"
 "   Files: GMarket.exe  GMarketBoot.exe  GMarketSetup.exe  AzeraIPhoneVideo.exe\r\n"
 "          AzeraMusic.exe  AzeraIPhone.dll  manifest.txt\r\n"
 "\r\n"
 "2. Create the folder  \\DiskA3\\Isv  if it does not exist.\r\n"
 "\r\n"
 "3. Copy  \\DiskA3\\GMarket\\GMarketBoot.exe  into  \\DiskA3\\Isv\r\n"
 "\r\n"
 "4. In \\DiskA3\\Isv rename  GMarketBoot.exe  to  MatWindowsCE_ha.exe\r\n"
 "   (if a MatWindowsCE_ha.exe is already there, rename that one to\r\n"
 "    MatWindowsCE_ha.original.exe first and keep it)\r\n"
 "\r\n"
 "5. Delete  \\DiskA3\\GMarket\\factory-mode.txt  if it exists, then restart the\r\n"
 "   head unit (car off, wait a minute, car on).\r\n"
 "\r\n"
 "UNDO (factory HGaMedia back)\r\n"
 "   Delete \\DiskA3\\Isv\\MatWindowsCE_ha.exe, or put an empty file named\r\n"
 "   factory-mode.txt into \\DiskA3\\GMarket, then restart. Quick temporary undo:\r\n"
 "   an empty file named AZERA-RESTORE-FACTORY.txt on the USB stick.\r\n"
 "\r\n"
 "ALTERNATIVE ROUTE (changes \\DiskA; only if the steps above do not start G Market)\r\n"
 "   a. Copy \\DiskA3\\GMarketRecovery\\writable.cgf into \\DiskA3 and restart.\r\n"
 "   b. In \\DiskA\\Application rename systemCfg.xml to systemCfg.factory.xml.\r\n"
 "   c. Copy \\DiskA3\\GMarketRecovery\\systemCfg.gmarket.xml into \\DiskA\\Application\r\n"
 "      and rename it there to systemCfg.xml (the factory file with one change:\r\n"
 "      PATH_Av=\"\\DiskA3\\GMarket\\GMarketBoot.exe\").\r\n"
 "   d. Delete \\DiskA3\\writable.cgf and restart.\r\n"
 "   Earlier tests found \\DiskA can go back to its old contents at a restart.\r\n"
 "   Undo: a, then put \\DiskA3\\GMarketRecovery\\systemCfg.original.xml back as\r\n"
 "   systemCfg.xml, then d.\r\n"
 "\r\n"
 "IPHONE USB DRIVER BY HAND\r\n"
 "   Copy \\DiskA3\\GMarketRecovery\\AzeraIPhone-backup\\AzeraIPhone.dll\r\n"
 "   (or \\DiskB\\GMarketSetup\\AzeraIPhone-backup\\AzeraIPhone.dll)\r\n"
 "   into \\DiskA3\\GMarket (unplug the iPhone first), then restart.\r\n"
 "\r\n"
 "LOGS\r\n"
 "   Setup > Copy logs to USB writes everything to \\DiskB\\GMarketLogs.\r\n";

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
