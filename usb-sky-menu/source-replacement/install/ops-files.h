/* File operations for GMarketSetup: install/repair, uninstall, driver backup/restore.
 * Nothing here touches HGaMedia, UComH or any factory file. */
#ifndef GM_INSTALL_OPS_FILES_H
#define GM_INSTALL_OPS_FILES_H
#include "update.h"
extern IA_API H FindWindowW(const W*,const W*);
extern IA_API int PostMessageW(H,U32,U32,U32);
#define OP_LOCK      L"\\DiskA3\\GMarket\\maintenance.lock"
#define OP_DRV_HOME  L"\\DiskA3\\GMarketRecovery\\AzeraIPhone-backup"
#define OP_DRV_USB   L"\\DiskB\\AzeraIPhone-backup"
#define OP_DRIVER    "AzeraIPhone.dll"

/* Hold GMarketBoot (it waits while the lock exists) and close a running G Market. */
static int op_quiesce(char*why){W lk[300],d[300];U32 i;H w;
 ia_mkdir(ia_path(d,IA_DIR,0));if(!ia_write_verified(ia_path(lk,OP_LOCK,0),"setup\r\n",7)){ia_scat(why,"could not create maintenance.lock");return 0;}
 w=FindWindowW(L"AzeraMenuAppWindow",0);if(!w)return 1;
 PostMessageW(w,0x10,0,0);                                          /* WM_CLOSE: G Market saves and exits */
 for(i=0;i<40&&FindWindowW(L"AzeraMenuAppWindow",0);i++)Sleep(500);
 if(FindWindowW(L"AzeraMenuAppWindow",0)){ia_scat(why,"G Market did not close");return 0;}
 Sleep(1500);return 1;}                                             /* let the process release its files */
static void op_release(void){W lk[300];ia_delete(ia_path(lk,OP_LOCK,0));}

static void op_join(W*out,const W*dir,const char*name){W nm[64];W*p=ia_cat(out,dir);*p++='\\';ia_ascii(nm,name);ia_cat(p,nm);}

/* Copy every file listed in <src>\manifest.txt into \DiskA3\GMarket (skipping
 * files that already match), then install the manifest itself. */
static int op_install_files(const W*src,char*why,U32*copied){W man[300],dst_dir[300],s[300],d[300];IA_MANIFEST m;U32 i;static char text[4100];int n;
 *copied=0;op_join(man,src,"manifest.txt");n=ia_read_small(man,text,sizeof text);
 if(n<=0||!ia_manifest_parse(text,&m)){ia_scat(why,"manifest.txt missing next to Setup");return 0;}
 if(!ia_manifest_find(&m,"GMarket.exe")||!ia_manifest_find(&m,"GMarketBoot.exe")){ia_scat(why,"package is incomplete (GMarket.exe / GMarketBoot.exe)");return 0;}
 for(i=0;i<m.count;i++){op_join(s,src,m.e[i].name);if(!ia_file_is(s,m.e[i].sha,m.e[i].size)){ia_scat(why,"package file damaged: ");ia_sappend(why,m.e[i].name);return 0;}}
 ia_path(dst_dir,IA_DIR,0);if(!ia_mkdir(dst_dir)){ia_scat(why,"could not create \\DiskA3\\GMarket");return 0;}
 for(i=0;i<m.count;i++){ia_path(d,IA_DIR,0);op_join(d,dst_dir,m.e[i].name);op_join(s,src,m.e[i].name);
  if(ia_file_is(d,m.e[i].sha,m.e[i].size))continue;
  if(!ia_copy_verified(s,d,m.e[i].sha,m.e[i].size)){ia_scat(why,"could not install ");ia_sappend(why,m.e[i].name);ia_sappend(why," (in use? restart, then Repair)");return 0;}
  (*copied)++;}
 { W im[300];if(!ia_write_verified(ia_path(im,IA_DIR,L"manifest.txt"),text,(U32)n)){ia_scat(why,"could not write manifest.txt");return 0;}}
 { W p[300];ia_delete(ia_path(p,IA_DIR,L"boot.pending"));ia_delete(ia_path(p,IA_DIR,L"boot.trial"));}   /* fresh start: no fallback carried over */
 ia_scat(why,m.version[0]?"installed version ":"installed");ia_sappend(why,m.version);return 1;}

/* Delete installed files whose bytes still match manifest.txt; keeps everything
 * else (recovery folder, logs, unknown files) and the running exe. */
static int op_uninstall_files(const W*self,char*why){W man[300],p[300],dir[300];IA_MANIFEST m;U32 i,kept=0,gone=0;char num[12];
 ia_path(man,IA_DIR,L"manifest.txt");ia_path(dir,IA_DIR,0);
 if(!ia_manifest_load(man,&m)){ia_scat(why,"nothing installed (no manifest.txt)");return 1;}
 for(i=0;i<m.count;i++){op_join(p,dir,m.e[i].name);
  if(ia_eq(p,self)||!ia_file_is(p,m.e[i].sha,m.e[i].size)){if(ia_exists(p))kept++;continue;}
  if(ia_delete(p))gone++;else kept++;}
 { static const W*extra[]={L"manifest.txt",L"boot.pending",L"boot.trial",0};U32 k;for(k=0;extra[k];k++)ia_delete(ia_path(p,IA_DIR,extra[k]));}
 ia_scat(why,"removed ");ia_utoa(num,gone);ia_sappend(why,num);ia_sappend(why," files");
 if(kept){ia_sappend(why,", kept ");ia_utoa(num,kept);ia_sappend(why,num);ia_sappend(why," (changed or in use)");}
 return 1;}

/* Driver backup: copy the installed, manifest-verified AzeraIPhone.dll to
 * \DiskA3\GMarketRecovery\AzeraIPhone-backup (and to the USB stick if present). */
static int op_driver_write_backup(const W*dir,const IA_ENTRY*e,const W*from,char*why){W d[300],mf[300];static char t[200];char hx[65],*q=t;
 if(!ia_mkdir(dir))return 0;op_join(d,dir,OP_DRIVER);
 if(!ia_file_is(d,e->sha,e->size)&&!ia_copy_verified(from,d,e->sha,e->size))return 0;
 ia_tohex(e->sha,32,hx);q=ia_scat(q,"version=driver\r\n" OP_DRIVER " ");q=ia_utoa(q,e->size);q=ia_scat(q," ");q=ia_scat(q,hx);q=ia_scat(q,"\r\n");
 op_join(mf,dir,"manifest.txt");(void)why;return ia_write_verified(mf,t,(U32)(q-t));}
static int op_driver_backup(char*why){W man[300],src[300],home[300],usb[300],usbroot[300];IA_MANIFEST m;const IA_ENTRY*e;
 ia_path(man,IA_DIR,L"manifest.txt");if(!ia_manifest_load(man,&m)||!(e=ia_manifest_find(&m,OP_DRIVER))){ia_scat(why,"no installed driver to back up");return 0;}
 ia_path(src,IA_DIR,0);op_join(src,src,OP_DRIVER);
 if(!ia_file_is(src,e->sha,e->size)){ia_scat(why,"installed driver does not match its manifest; not backed up");return 0;}
 if(!op_driver_write_backup(ia_path(home,OP_DRV_HOME,0),e,src,why)){ia_scat(why,"could not write the backup on DiskA3");return 0;}
 ia_scat(why,"driver backed up to \\DiskA3\\GMarketRecovery");
 if(ia_isdir(ia_path(usbroot,IA_USB,0))){if(op_driver_write_backup(ia_path(usb,OP_DRV_USB,0),e,src,why))ia_sappend(why," and the USB stick");else ia_sappend(why," (USB copy failed)");}
 return 1;}
/* Restore the driver from a backup folder (USB first, then DiskA3). */
static int op_driver_restore(const W*extra_dir,char*why){const W*dirs[3];W a[300],b[300],man[300],src[300],dst[300];U32 k;IA_MANIFEST bk,inst;IA_ENTRY*ie;static char text[4100];
 dirs[0]=extra_dir;dirs[1]=ia_path(a,OP_DRV_USB,0);dirs[2]=ia_path(b,OP_DRV_HOME,0);
 for(k=0;k<3;k++){const IA_ENTRY*e;if(!dirs[k])continue;op_join(man,dirs[k],"manifest.txt");
  if(!ia_manifest_load(man,&bk)||!(e=ia_manifest_find(&bk,OP_DRIVER)))continue;
  op_join(src,dirs[k],OP_DRIVER);if(!ia_file_is(src,e->sha,e->size))continue;
  ia_path(dst,IA_DIR,0);op_join(dst,dst,OP_DRIVER);
  if(!ia_copy_verified(src,dst,e->sha,e->size)){ia_scat(why,"driver file is in use: unplug the iPhone, restart, then Restore driver");return 0;}
  ia_path(man,IA_DIR,L"manifest.txt");
  if(ia_manifest_load(man,&inst)){ie=(IA_ENTRY*)ia_manifest_find(&inst,OP_DRIVER);
   if(!ie&&inst.count<IA_MAX_ENTRIES)ie=&inst.e[inst.count++];
   if(ie){*ie=*e;if(!ia_write_verified(man,text,ia_manifest_text(&inst,text))){ia_scat(why,"driver restored but manifest.txt not updated");return 0;}}}
  ia_scat(why,"driver restored; restart the head unit to load it");return 1;}
 ia_scat(why,"no valid driver backup found (USB or DiskA3)");return 0;}
#endif
