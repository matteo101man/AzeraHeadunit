/* Host test for ops-files.h. argv[1] = empty test root. */
#define IA_HOST_TEST 1
#include <stdio.h>
#include <string.h>
#include "../ops-files.h"
static int bad;
static void ok(const char*name,int c,const char*why){printf("%s %s%s%s\n",c?"PASS":"FAIL",name,why?"  -> ":"",why?why:"");if(!c)bad++;}
static void dir(const W*rel){W p[300];CreateDirectoryW(ia_path(p,rel,0),0);}
static void put(const W*rel,const char*data,U32 n){W p[300];H f=CreateFileW(ia_path(p,rel,0),0x40000000u,0,0,2,0x80,0);U32 w;WriteFile(f,data,n,&w,0);CloseHandle(f);}
static void hexsha(const char*d,U32 n,char*hx){IA_SHA s;U8 h[32];ia_sha_init(&s);ia_sha_add(&s,d,n);ia_sha_done(&s,h);ia_tohex(h,32,hx);}
int main(int argc,char**argv){char why[300],man[600],h1[65],h2[65],h3[65];U32 copied;W src[300],p[300];int r;
 ia_ascii(ia_root,argv[1]);
 dir(L"\\DiskA3");dir(L"\\DiskA3\\GMarketRecovery");dir(L"\\DiskB");dir(L"\\DiskB\\GMarketSetup");
 put(L"\\DiskB\\GMarketSetup\\GMarket.exe","APP-v1",6);put(L"\\DiskB\\GMarketSetup\\GMarketBoot.exe","BOOT",4);put(L"\\DiskB\\GMarketSetup\\AzeraIPhone.dll","DRIVER-GOOD",11);
 hexsha("APP-v1",6,h1);hexsha("BOOT",4,h2);hexsha("DRIVER-GOOD",11,h3);
 snprintf(man,sizeof man,"version=1.0\r\nGMarket.exe 6 %s\r\nGMarketBoot.exe 4 %s\r\nAzeraIPhone.dll 11 %s\r\n",h1,h2,h3);put(L"\\DiskB\\GMarketSetup\\manifest.txt",man,(U32)strlen(man));
 ia_path(src,L"\\DiskB\\GMarketSetup",0);
 why[0]=0;r=op_install_files(src,why,&copied);ok("install copies all package files",r&&copied==3,why);
 why[0]=0;r=op_install_files(src,why,&copied);ok("repair with nothing wrong copies nothing",r&&copied==0,why);
 put(L"\\DiskA3\\GMarket\\GMarket.exe","BROKEN",6);
 why[0]=0;r=op_install_files(src,why,&copied);ok("repair replaces only the damaged file",r&&copied==1,why);
 put(L"\\DiskB\\GMarketSetup\\GMarketBoot.exe","BOOX",4);
 why[0]=0;r=op_install_files(src,why,&copied);ok("damaged package is refused",!r,why);
 put(L"\\DiskB\\GMarketSetup\\GMarketBoot.exe","BOOT",4);
 why[0]=0;r=op_driver_backup(why);ok("driver backup to DiskA3 and USB",r&&ia_exists(ia_path(p,L"\\DiskA3\\GMarketRecovery\\AzeraIPhone-backup\\AzeraIPhone.dll",0))&&ia_exists(ia_path(p,L"\\DiskB\\AzeraIPhone-backup\\AzeraIPhone.dll",0)),why);
 put(L"\\DiskA3\\GMarket\\AzeraIPhone.dll","DRIVER-BROKEN",13);
 why[0]=0;r=op_driver_backup(why);ok("a broken driver is not backed up",!r,why);
 why[0]=0;r=op_driver_restore(0,why);
 { U8 h[32];U32 n;ia_hash_file(ia_path(p,L"\\DiskA3\\GMarket\\AzeraIPhone.dll",0),h,&n);ok("driver restored from backup",r&&n==11,why);}
 DeleteFileW(ia_path(p,L"\\DiskB\\AzeraIPhone-backup\\AzeraIPhone.dll",0));put(L"\\DiskA3\\GMarket\\AzeraIPhone.dll","X",1);
 why[0]=0;r=op_driver_restore(0,why);ok("falls back to the DiskA3 backup when the USB copy is gone",r,why);
 put(L"\\DiskA3\\GMarket\\notes.txt","mine",4);put(L"\\DiskA3\\GMarket\\GMarketBoot.exe","CHANGED",7);
 why[0]=0;r=op_uninstall_files(L"",why);
 ok("uninstall removes matching files only",r&&ia_absent(ia_path(p,L"\\DiskA3\\GMarket\\GMarket.exe",0))&&ia_exists(ia_path(p,L"\\DiskA3\\GMarket\\notes.txt",0))&&ia_exists(ia_path(p,L"\\DiskA3\\GMarket\\GMarketBoot.exe",0)),why);
 ok("recovery folder kept",ia_exists(ia_path(p,L"\\DiskA3\\GMarketRecovery\\AzeraIPhone-backup\\AzeraIPhone.dll",0)),0);
 return bad?1:0;}
