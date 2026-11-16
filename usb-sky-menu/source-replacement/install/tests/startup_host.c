/* Host test for ops-startup.h. argv[1] = empty test root, argv[2] = factory systemCfg.xml. */
#define IA_HOST_TEST 1
#include <stdio.h>
#include <string.h>
#include "../ops-manual.h"
static int bad;
static void ok(const char*name,int c){printf("%s %s\n",c?"PASS":"FAIL",name);if(!c)bad++;}
static char argv1[300];
static void mk(const char*rel){char p[600];W w[600];snprintf(p,sizeof p,"%s%s",argv1,rel);ia_ascii(w,p);CreateDirectoryW(w,0);}
static void put(const W*rel,const char*data,int n){W p[300];H f=CreateFileW(ia_path(p,rel,0),0x40000000u,0,0,2,0x80,0);U32 w;WriteFile(f,data,(U32)n,&w,0);CloseHandle(f);}
int main(int argc,char**argv){static char fac[8192];FILE*fp=fopen(argv[2],"rb");int n=(int)fread(fac,1,sizeof fac,fp),r;char why[200];W p[300];
 fclose(fp);strcpy(argv1,argv[1]);ia_ascii(ia_root,argv[1]);
 mk("\\DiskA");mk("\\DiskA\\Application");mk("\\DiskA3");mk("\\DiskA3\\GMarketRecovery");
 put(IA_SYSCFG,fac,n);
 why[0]=0;r=op_startup(SC_GMARKET,why);printf("  -> %s\n",why);
 ok("switch to G Market when DiskA is writable",r==OP_DONE&&op_startup_state()==SC_GMARKET);
 ok("factory systemCfg backed up exactly",ia_read_small(ia_path(p,OP_CFGBACKUP,0),op_new,sizeof op_new)==n&&!memcmp(op_new,fac,n));
 why[0]=0;r=op_startup(SC_GMARKET,why);ok("second run reports already done",r==OP_DONE);
 put(L"\\DiskA\\readonly.flag","x",1);
 why[0]=0;r=op_startup(SC_FACTORY,why);printf("  -> %s\n",why);
 ok("read-only DiskA asks for a restart",r==OP_RESTART&&op_startup_state()==SC_GMARKET);
 ok("writable.cgf created and change recorded",ia_exists(ia_path(p,IA_WRITABLE,0))&&op_pending(0)==SC_FACTORY);
 DeleteFileW(ia_path(p,L"\\DiskA\\readonly.flag",0));            /* "restart": writable.cgf honoured */
 why[0]=0;r=op_startup(op_pending(0),why);printf("  -> %s\n",why);
 ok("after restart the change finishes",r==OP_DONE&&op_startup_state()==SC_FACTORY);
 ok("writable.cgf and pending record removed",ia_absent(ia_path(p,IA_WRITABLE,0))&&!op_pending(0));
 { static char now[8192];int m=ia_read_small(ia_path(p,IA_SYSCFG,0),now,sizeof now);ok("factory bytes restored exactly",m==n&&!memcmp(now,fac,n));}
 put(L"\\DiskA\\readonly.flag","x",1);
 why[0]=0;r=op_startup(SC_GMARKET,why);
 why[0]=0;r=op_startup(op_pending(0),why);printf("  -> %s\n",why);
 ok("still read-only after the restart: fails cleanly and cleans up",r==OP_FAIL&&op_startup_state()==SC_FACTORY&&ia_absent(ia_path(p,IA_WRITABLE,0))&&!op_pending(0));
 DeleteFileW(ia_path(p,L"\\DiskA\\readonly.flag",0));
 put(IA_SYSCFG,fac,n);mk("\\DiskB");
 ok("manual steps prepared",op_manual_prepare());
 { static char g[8192];int m=ia_read_small(ia_path(p,OP_MAN_CFG_GM,0),g,sizeof g);
   ok("manual G Market systemCfg differs only in PATH_Av",m>0&&sc_state(g,m)==SC_GMARKET&&sc_with_value(g,m,SC_FACTORY_VALUE,op_new,sizeof op_new)==n&&!memcmp(op_new,fac,n));}
 ok("manual writable.cgf ready to copy",ia_exists(ia_path(p,OP_MAN_WRITABLE,0)));
 ok("manual text on head unit and USB",ia_exists(ia_path(p,OP_MAN_FILE,0))&&ia_exists(ia_path(p,OP_MAN_USB,0)));
 put(IA_SYSCFG,"<x PATH_Av=\"\\Other.exe\"/>",25);
 why[0]=0;r=op_startup(SC_GMARKET,why);ok("unknown AV program is left alone",r==OP_FAIL&&op_startup_state()==SC_UNKNOWN);
 return bad?1:0;}
