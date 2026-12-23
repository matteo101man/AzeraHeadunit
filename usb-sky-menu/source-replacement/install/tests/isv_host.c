/* Host test for isv.h (Setup's ISV-slot install/remove) and ops-logs.h. argv[1] = empty test root. */
#define IA_HOST_TEST 1
#include <stdio.h>
#include <string.h>
#include "../ops-files.h"
#include "../ops-logs.h"
#include "../bt-bridge.h"
static int bad;
static void ok(const char*name,int c,const char*why){printf("%s %s%s%s\n",c?"PASS":"FAIL",name,why&&*why?"  -> ":"",why?why:"");if(!c)bad++;}
static void dir(const W*rel){W p[300];CreateDirectoryW(ia_path(p,rel,0),0);}
static void put(const W*rel,const char*data,U32 n){W p[300];H f=CreateFileW(ia_path(p,rel,0),0x40000000u,0,0,2,0x80,0);U32 w;WriteFile(f,data,n,&w,0);CloseHandle(f);}
static int is(const W*rel,const char*data,U32 n){W p[300];char b[64];int m=ia_read_small(ia_path(p,rel,0),b,sizeof b);return m==(int)n&&!memcmp(b,data,n);}
static int has(const W*rel){W p[300];return ia_exists(ia_path(p,rel,0));}
static void hexsha(const char*d,U32 n,char*hx){IA_SHA s;U8 h[32];ia_sha_init(&s);ia_sha_add(&s,d,n);ia_sha_done(&s,h);ia_tohex(h,32,hx);}
static void package(const char*boot){char man[600],h1[65],h2[65];
 put(L"\\DiskB\\GMarketSetup\\GMarket.exe","APP-v1",6);put(L"\\DiskB\\GMarketSetup\\GMarketBoot.exe",boot,(U32)strlen(boot));
 hexsha("APP-v1",6,h1);hexsha(boot,(U32)strlen(boot),h2);
 snprintf(man,sizeof man,"version=1.2\r\nGMarket.exe 6 %s\r\nGMarketBoot.exe %u %s\r\n",h1,(unsigned)strlen(boot),h2);put(L"\\DiskB\\GMarketSetup\\manifest.txt",man,(U32)strlen(man));}
int main(int argc,char**argv){char why[300];U32 copied;W src[300];int r;
 ia_ascii(ia_root,argv[1]);
 dir(L"\\DiskA3");dir(L"\\DiskA3\\GMarketRecovery");dir(L"\\DiskB");dir(L"\\DiskB\\GMarketSetup");dir(L"\\DiskA");dir(L"\\DiskA\\Application");
 { static const char cfg[]="<Install PATH_Av=\"\\DiskA\\Application\\AV\\HGaMedia.exe\" />";put(L"\\DiskA\\Application\\systemCfg.xml",cfg,sizeof cfg-1);}
 ia_path(src,L"\\DiskB\\GMarketSetup",0);package("BOOT-1");
 why[0]=0;r=op_install_files(src,why,&copied);ok("package installed",r,why);
 ok("empty ISV slot seen as empty",ia_isv_state()==IA_ISV_NONE,0);
 why[0]=0;r=ia_isv_install(why);ok("launcher copied into the ISV slot",r&&is(IA_ISV_EXE,"BOOT-1",6),why);
 ok("ISV slot seen as ours and active",ia_isv_state()==IA_ISV_OURS&&ia_isv_active(),0);
 why[0]=0;r=ia_isv_install(why);ok("second install is a no-op",r&&is(IA_ISV_EXE,"BOOT-1",6),why);

 why[0]=0;r=ia_isv_remove(why);ok("restore factory: slot emptied, factory-mode set",r&&!has(IA_ISV_EXE)&&ia_factory_mode()&&!ia_isv_active(),why);
 ok("restore factory: empty Isv folder removed",!has(IA_ISV_DIR),0);
 why[0]=0;r=ia_isv_install(why);ok("reinstall clears factory-mode",r&&!ia_factory_mode()&&ia_isv_active(),why);

 package("BOOT-2");why[0]=0;r=op_install_files(src,why,&copied);
 ok("older launcher in the slot still counts as ours after an upgrade",r&&ia_isv_state()==IA_ISV_OURS,why);
 why[0]=0;r=ia_isv_install(why);ok("repair puts the new launcher in the slot, nothing backed up",r&&is(IA_ISV_EXE,"BOOT-2",6)&&!has(IA_ISV_ORIGINAL),why);

 why[0]=0;ia_isv_remove(why);dir(IA_ISV_DIR);put(IA_ISV_EXE,"SOMEONE-ELSE",12);DeleteFileW(ia_path(src,IA_ISV_RECORD,0));ia_path(src,L"\\DiskB\\GMarketSetup",0);
 ok("a foreign program in the slot is seen as foreign",ia_isv_state()==IA_ISV_FOREIGN,0);
 why[0]=0;r=ia_isv_install(why);ok("install backs up the foreign program first",r&&is(IA_ISV_ORIGINAL,"SOMEONE-ELSE",12)&&is(IA_ISV_EXE,"BOOT-2",6),why);
 why[0]=0;r=ia_isv_remove(why);ok("restore factory puts the foreign program back",r&&is(IA_ISV_EXE,"SOMEONE-ELSE",12)&&!has(IA_ISV_ORIGINAL),why);
 why[0]=0;r=ia_isv_remove(why);ok("restore factory never deletes a foreign program",r&&is(IA_ISV_EXE,"SOMEONE-ELSE",12),why);

 { W p[300];H f;why[0]=0;ia_isv_install(why);f=CreateFileW(ia_path(p,IA_ISV_EXE,0),0x80000000u,0,0,3,0x80,0);   /* running launcher: no sharing */
   why[0]=0;r=ia_isv_remove(why);ok("slot file in use: factory-mode still switches G Market off",r&&ia_factory_mode()&&has(IA_ISV_EXE)&&!ia_isv_active(),why);CloseHandle(f);}

 put(L"\\DiskA3\\GMarketRecovery\\boot.log","t=1 GMarketBoot start\r\n",23);put(L"\\DiskA3\\GMarket\\boot.pending","1\r\n",3);
 put(L"\\DiskA3\\GMarketRecovery\\AzeraIPhone.pair","secret",6);
 dir(L"\\DiskA3\\DumpFiles");dir(L"\\DiskA3\\DumpFiles\\Ce111706-01");put(L"\\DiskA3\\DumpFiles\\Ce111706-01\\Ce111706-01.kdmp","MDMP",4);
 why[0]=0;r=op_collect_logs("Setup 1.2","Setup: Copy logs to USB",why);
 ok("logs: state.txt and logs copied to the stick",r&&has(L"\\DiskB\\GMarketLogs\\state.txt")&&has(L"\\DiskB\\GMarketLogs\\Recovery-boot.log")&&has(L"\\DiskB\\GMarketLogs\\DiskA-systemCfg.xml"),why);
 ok("logs: pairing record not copied",!has(L"\\DiskB\\GMarketLogs\\Recovery-AzeraIPhone.pair"),0);
 ok("logs: Windows CE crash dumps copied",has(L"\\DiskB\\GMarketLogs\\Dump-Ce111706-01-Ce111706-01.kdmp"),0);
 ok("logs: reason recorded in history.txt",has(L"\\DiskB\\GMarketLogs\\history.txt"),0);
 { W p[300];static char t[24576];int n=ia_read_small(ia_path(p,L"\\DiskB\\GMarketLogs\\state.txt",0),t,sizeof t);
   ok("logs: state.txt names the ISV slot, factory mode and the folders",n>0&&strstr(t,"ISV slot")&&strstr(t,"factory-mode.txt: present")&&strstr(t,"MatWindowsCE_ha.exe  ")&&strstr(t,"factory HGaMedia"),t);}
 { W p[300];RemoveDirectoryW(ia_path(p,L"\\DiskB\\GMarketLogs",0));}

 /* ---- Bluetooth bridge (bt-bridge.h), with the car's real factory BT files ---- */
 { W p[300],q[300];static char t[IA_BT_NEO_SIZE+16];static char sbuf[IA_BT_NEO_SIZE+16];int n,ns,diff=0,sdiff=0;U32 k;
   dir(L"\\DiskA3\\GMarket");put(L"\\DiskA3\\GMarket\\ABH.dll","ABH-test",8);
   why[0]=0;r=ia_bt_install(why);ok("bt: install patches the factory btNeoP and copies its files",r&&ia_bt_installed()&&strstr(why,"Bluetooth bridge installed")&&has(L"\\DiskA3\\GMarketBT\\btNeoP-std.exe")&&has(L"\\DiskA3\\GMarketBT\\BTDB.dll")&&has(L"\\DiskA3\\GMarketBT\\sqlite.dll")&&is(L"\\DiskA3\\GMarketBT\\ABH.dll","ABH-test",8),why);
   { H f=CreateFileW(ia_path(p,L"\\DiskA3\\GMarketBT\\btNeoP.exe",0),0x80000000u,1,0,3,0x80,0);U32 got=0;
     H fs=CreateFileW(ia_path(p,L"\\DiskA3\\GMarketBT\\btNeoP-std.exe",0),0x80000000u,1,0,3,0x80,0);U32 gots=0;
     static U8 o[IA_BT_NEO_SIZE];H g=CreateFileW(ia_path(q,IA_BT_FACTORY_DIR,L"btNeoP.exe"),0x80000000u,1,0,3,0x80,0);U32 got2=0;
     ReadFile(f,t,sizeof t,&got,0);CloseHandle(f);ReadFile(fs,sbuf,sizeof sbuf,&gots,0);CloseHandle(fs);ReadFile(g,o,sizeof o,&got2,0);CloseHandle(g);n=(int)got;ns=(int)gots;
     for(k=0;k<got&&k<got2;k++)if((U8)t[k]!=o[k])diff++;
     for(k=0;k<gots&&k<got2;k++)if((U8)sbuf[k]!=o[k])sdiff++;
     ok("bt: btNeoP-std.exe differs from factory btNeoP only in the import name (ABH.dll)",ns==(int)IA_BT_NEO_SIZE&&got2==IA_BT_NEO_SIZE&&sdiff==3&&!memcmp(sbuf+IA_BT_NEO_PATCH,"ABH.dll",7)&&!memcmp(o+IA_BT_NEO_PATCH,"HMI.dll",7),0);
     ok("bt: btNeoP.exe differs from factory btNeoP only in ABH.dll and the 5 verified speed patches",n==(int)IA_BT_NEO_SIZE&&got2==IA_BT_NEO_SIZE&&diff==14&&!memcmp(t+IA_BT_NEO_PATCH,"ABH.dll",7)&&!memcmp(o+IA_BT_NEO_PATCH,"HMI.dll",7)&&!memcmp(t+IA_BT_NEO_DELAY,ia_bt_delay_new,4)&&!memcmp(o+IA_BT_NEO_DELAY,ia_bt_delay_old,4)&&!memcmp(t+IA_BT_NEO_RECON_TO,ia_bt_recon_new,8)&&!memcmp(o+IA_BT_NEO_RECON_TO,ia_bt_recon_old,8)&&!memcmp(t+IA_BT_NEO_INIT_SLP,ia_bt_initslp_new,4)&&!memcmp(o+IA_BT_NEO_INIT_SLP,ia_bt_initslp_old,4)&&!memcmp(t+IA_BT_NEO_AVRC_SLP,ia_bt_avrcslp_new,4)&&!memcmp(o+IA_BT_NEO_AVRC_SLP,ia_bt_avrcslp_old,4)&&!memcmp(t+IA_BT_NEO_QMEMSET,ia_bt_qmemset_new,4)&&!memcmp(o+IA_BT_NEO_QMEMSET,ia_bt_qmemset_old,4),0);}
   ia_bt_remove(why);ok("bt: restore factory removes \\DiskA3\\GMarketBT, factory files untouched",!ia_bt_installed()&&!has(L"\\DiskA3\\GMarketBT\\btNeoP-std.exe")&&!has(L"\\DiskA3\\GMarketBT\\BTDB.dll")&&!ia_isdir(ia_path(p,IA_BT_DIR,0))&&has(L"\\DiskA\\Application\\BT\\btNeoP.exe"),0);
   put(L"\\DiskA\\Application\\BT\\btNeoP.exe","another version",15);
   why[0]=0;r=ia_bt_install(why);ok("bt: a different btNeoP version is skipped (nothing installed, Setup not failed)",r&&!ia_bt_installed()&&strstr(why,"different btNeoP"),why);}
 return bad?1:0;}
