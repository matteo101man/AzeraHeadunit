/* The factory ISV slot: how G Market starts at boot without writing to DiskA.
 *
 * The car's \DiskA\Application\systemCfg.xml has
 *     isv="true"   PATH_Isv="\DiskA3\Isv\MatWindowsCE_ha.exe"
 * and UComH_New.exe starts that program at every boot, right after HGaMedia
 * (0x162A0: PATH_Isv, launched without waiting for a registration). The file is
 * not on the factory unit, and \DiskA3 is the one drive whose changes survive a
 * restart, so a copy of GMarketBoot.exe under that name starts at every boot.
 * Started from there, GMarketBoot lets HGaMedia finish starting, closes it,
 * starts G Market in HGaMedia's place and closes HGaMedia again if anything
 * restarts it (boot.c).
 *
 * factory-mode.txt (written by Setup's Restore factory / Uninstall) makes
 * GMarketBoot leave the factory software alone, in either seat. */
#ifndef GM_INSTALL_ISV_H
#define GM_INSTALL_ISV_H
#include "update.h"
#define IA_ISV_DIR      L"\\DiskA3\\Isv"
#define IA_ISV_EXE      L"\\DiskA3\\Isv\\MatWindowsCE_ha.exe"
#define IA_ISV_NAME     L"MatWindowsCE_ha.exe"
#define IA_ISV_ORIGINAL L"\\DiskA3\\GMarketRecovery\\MatWindowsCE_ha.original.exe"   /* only if one was already there */
#define IA_ISV_RECORD   L"\\DiskA3\\GMarketRecovery\\isv-installed.txt"              /* size + SHA-256 of the copy Setup put there */
#define IA_FACTORY_MODE L"\\DiskA3\\GMarket\\factory-mode.txt"

/* "<size> <sha256hex>" of a file; 1 if read. */
static int ia_isv_read_record(U32*size,U8 sha[32]){W p[300];char t[100];int n=ia_read_small(ia_path(p,IA_ISV_RECORD,0),t,sizeof t);U32 v=0;const char*q=t;
 if(n<66)return 0;while(*q>='0'&&*q<='9'){v=v*10+(U32)(*q-'0');q++;}if(*q!=' ')return 0;*size=v;return ia_unhex(q+1,sha,32);}
static int ia_isv_write_record(U32 size,const U8 sha[32]){W p[300];char t[100],*q=t;q=ia_utoa(q,size);q=ia_scat(q," ");ia_tohex(sha,32,q);q+=64;q=ia_scat(q,"\r\n");
 return ia_write_verified(ia_path(p,IA_ISV_RECORD,0),t,(U32)(q-t));}

enum{IA_ISV_NONE,IA_ISV_OURS,IA_ISV_FOREIGN};
/* What sits in the ISV slot: nothing, a copy Setup installed (current or an
 * earlier version), or some other program. */
static int ia_isv_state(void){W p[300],man[300];U8 h[32],rh[32];U32 n,rn;IA_MANIFEST m;const IA_ENTRY*e;
 ia_path(p,IA_ISV_EXE,0);if(ia_absent(p))return IA_ISV_NONE;
 if(!ia_hash_file(p,h,&n))return IA_ISV_FOREIGN;
 if(ia_manifest_load(ia_path(man,IA_DIR,L"manifest.txt"),&m)&&(e=ia_manifest_find(&m,"GMarketBoot.exe"))&&e->size==n&&!ia_mcmp(e->sha,h,32))return IA_ISV_OURS;
 if(ia_isv_read_record(&rn,rh)&&rn==n&&!ia_mcmp(rh,h,32))return IA_ISV_OURS;
 return IA_ISV_FOREIGN;}
static int ia_factory_mode(void){W p[300];return ia_exists(ia_path(p,IA_FACTORY_MODE,0));}
/* 1 when G Market starts at the next boot through the ISV slot. */
static int ia_isv_active(void){return ia_isv_state()==IA_ISV_OURS&&!ia_factory_mode();}

/* Put the installed GMarketBoot.exe into the ISV slot (keeping any program that
 * was already there) and clear factory mode. */
static int ia_isv_install(char*why){W man[300],src[300],dst[300],dir[300],orig[300],fm[300];IA_MANIFEST m;const IA_ENTRY*e;int st;
 ia_path(man,IA_DIR,L"manifest.txt");
 if(!ia_manifest_load(man,&m)||!(e=ia_manifest_find(&m,"GMarketBoot.exe"))){ia_scat(why,"GMarketBoot.exe is not installed");return 0;}
 ia_path(src,IA_DIR,L"GMarketBoot.exe");if(!ia_file_is(src,e->sha,e->size)){ia_scat(why,"installed GMarketBoot.exe is damaged; run Repair");return 0;}
 if(!ia_mkdir(ia_path(dir,IA_ISV_DIR,0))){ia_scat(why,"could not create \\DiskA3\\Isv");return 0;}
 ia_path(dst,IA_ISV_EXE,0);st=ia_isv_state();
 if(st==IA_ISV_FOREIGN){U8 h[32];U32 n;ia_path(orig,IA_ISV_ORIGINAL,0);
  if(ia_absent(orig)){if(!ia_hash_file(dst,h,&n)||!ia_copy_verified(dst,orig,h,n)){ia_scat(why,"could not back up the program already in \\DiskA3\\Isv");return 0;}}}
 if(!ia_file_is(dst,e->sha,e->size)&&!ia_copy_verified(src,dst,e->sha,e->size)){ia_scat(why,"could not write \\DiskA3\\Isv\\MatWindowsCE_ha.exe (in use? restart, then Repair)");return 0;}
 if(!ia_isv_write_record(e->size,e->sha)){ia_scat(why,"could not write isv-installed.txt");return 0;}
 if(!ia_delete(ia_path(fm,IA_FACTORY_MODE,0))){ia_scat(why,"could not remove factory-mode.txt");return 0;}
 return 1;}

/* Stop G Market starting through the ISV slot. factory-mode.txt goes first: it
 * works at once even while the slot's copy is running and cannot be deleted. */
static int ia_isv_remove(char*why){W fm[300],dst[300],orig[300],dir[300],gm[300];int st=ia_isv_state();
 ia_mkdir(ia_path(gm,IA_DIR,0));
 if(!ia_write_verified(ia_path(fm,IA_FACTORY_MODE,0),"factory\r\n",9)){ia_scat(why,"could not write factory-mode.txt");return 0;}
 ia_path(dst,IA_ISV_EXE,0);ia_path(orig,IA_ISV_ORIGINAL,0);
 if(st==IA_ISV_OURS){
  if(!ia_delete(dst)){ia_scat(why,"G Market is switched off; its start file is in use and goes on the next Restore after a restart");return 1;}
  if(ia_exists(orig)){U8 h[32];U32 n;if(ia_hash_file(orig,h,&n)&&ia_copy_verified(orig,dst,h,n))ia_delete(orig);}
  else RemoveDirectoryW(ia_path(dir,IA_ISV_DIR,0));}   /* only if empty */
 return 1;}

/* \DiskA3\Isv\MatMessage.dll (hgamedia-hook/hook.c): HGaMedia loads it at every
 * start and it adds "Open G Market" / "Copy logs to USB" to HGaMedia's Sound
 * screen. Another DLL already there (an older Homebrew loader) is kept in
 * GMarketRecovery and put back by Restore factory / Uninstall. */
#define IA_HOOK_DLL      L"\\DiskA3\\Isv\\MatMessage.dll"
#define IA_HOOK_ORIGINAL L"\\DiskA3\\GMarketRecovery\\MatMessage.original.dll"
static int ia_hook_install(char*why){W src[300],dst[300],orig[300];U8 h[32],d[32];U32 n,dn,k;
 ia_path(src,IA_DIR,L"MatMessage.dll");if(!ia_hash_file(src,h,&n)){ia_sappend(why,"; HGaMedia buttons skipped (MatMessage.dll not installed)");return 1;}
 ia_path(dst,IA_HOOK_DLL,0);ia_path(orig,IA_HOOK_ORIGINAL,0);
 if(ia_exists(dst)&&ia_hash_file(dst,d,&dn)&&(dn!=n||ia_mcmp(d,h,32))&&ia_absent(orig)){   /* someone else's DLL: keep it */
  U8 o[32];U32 on;if(!ia_hash_file(dst,o,&on)||!ia_copy_verified(dst,orig,o,on)){ia_sappend(why,"; HGaMedia buttons: could not back up the existing MatMessage.dll");return 0;}}
 for(k=0;k<2;k++)if(ia_copy_verified(src,dst,h,n)){ia_sappend(why,"; HGaMedia buttons installed");return 1;}
 ia_sappend(why,"; HGaMedia buttons: MatMessage.dll copy failed (HGaMedia may be using it: restart and Repair)");return 1;}
static void ia_hook_remove(char*why){W src[300],dst[300],orig[300];U8 h[32],d[32];U32 n,dn;
 ia_path(src,IA_DIR,L"MatMessage.dll");ia_path(dst,IA_HOOK_DLL,0);ia_path(orig,IA_HOOK_ORIGINAL,0);
 if(ia_exists(dst)&&ia_hash_file(src,h,&n)&&ia_hash_file(dst,d,&dn)&&dn==n&&!ia_mcmp(d,h,32)){
  if(!ia_delete(dst)){if(why)ia_sappend(why,"; HGaMedia buttons stay until the next Restore after a restart (file in use)");return;}
  if(ia_exists(orig)){U8 o[32];U32 on;if(ia_hash_file(orig,o,&on)&&ia_copy_verified(orig,dst,o,on))ia_delete(orig);}
  if(why)ia_sappend(why,"; HGaMedia buttons removed");}}
#endif
