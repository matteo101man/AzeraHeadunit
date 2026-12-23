/* Setup > "Copy logs to USB": everything needed to see why G Market did or did
 * not start, copied to \DiskB\GMarketLogs. Reads the head unit only; writes
 * only to the USB stick. Pairing records and other non-log files are skipped.
 *
 * Staging mode (op_collect_logs_stage): the same report into
 * \DiskA3\GMarket\logstage, for G Market to upload to its cloud (POST /logs,
 * ui/cloud.c) when Wi-Fi is online. Smaller (1 MB per file, 4 MB in all, one
 * crash dump), no history.txt, and ready.txt last. Logs themselves still go
 * to \DiskB\GMarketLogs only; the stage holds copies until they are sent.
 * car-key.txt (the car's cloud secret) is never copied, in either mode. */
#ifndef GM_INSTALL_OPS_LOGS_H
#define GM_INSTALL_OPS_LOGS_H
#include "isv.h"
#include "ops-startup.h"
extern IA_API H FindFirstFileW(const W*,void*);
extern IA_API int FindNextFileW(H,void*);
extern IA_API int FindClose(H);
#define OP_LOGS_USB L"\\DiskB\\GMarketLogs"
#define OP_LOGS_STAGE L"\\DiskA3\\GMarket\\logstage"
static const W*op_logs_dest=OP_LOGS_USB;static int op_logs_staging;static U32 op_logs_budget;
/* 1 when a file of this size may still be copied (staging keeps under its budget). */
static int op_logs_fits(U32 hi,U32 lo,U32 usb_cap){if(hi)return 0;if(!op_logs_staging)return lo<=usb_cap;if(lo>(1u<<20)||lo>op_logs_budget)return 0;op_logs_budget-=lo;return 1;}
static int op_logs_secret(const W*n){const char*k="car-key.txt";U32 i;for(i=0;k[i];i++){W c=n[i];if(c>='A'&&c<='Z')c=(W)(c+32);if(c!=(W)k[i])return 0;}return n[i]==0;}
#ifdef IA_HOST_TEST
typedef struct{U32 attr;U32 c[2],a[2],w[2];U32 hi,lo;U32 r0,r1;W name[260];W alt[14];U32 pad[4];} OP_FIND;
#else
typedef struct{U32 attr;U32 c[2],a[2],w[2];U32 hi,lo;U32 oid;W name[260];} OP_FIND;
extern IA_API H LoadLibraryW(const W*);
extern IA_API int FreeLibrary(H);
extern void*GetProcAddressW(H,const W*);
#endif

static char op_logs_text[24576];
static char*op_ap(char*q,const char*s){char*end=op_logs_text+sizeof op_logs_text-1;while(*s&&q<end)*q++=*s++;*q=0;return q;}
static char*op_apw(char*q,const W*s){char c[2]={0,0};while(*s){c[0]=*s<128?(char)*s:'?';q=op_ap(q,c);s++;}return q;}
static char*op_apu(char*q,U32 v){char t[12];ia_utoa(t,v);return op_ap(q,t);}

/* "<dir>:" then one line per entry: name, size or <dir>. */
static char*op_logs_list(char*q,const W*dir){W pat[300];OP_FIND fd;H h;
 q=op_apw(q,dir);q=op_ap(q,":\r\n");ia_path(pat,dir,L"*");h=FindFirstFileW(pat,&fd);
 if(h==BAD)return op_ap(q,"  (missing or empty)\r\n");
 do{q=op_ap(q,"  ");q=op_apw(q,fd.name);q=op_ap(q,"  ");if(fd.attr&16)q=op_ap(q,"<dir>");else q=op_apu(q,fd.lo);q=op_ap(q,"\r\n");}while(FindNextFileW(h,&fd));
 FindClose(h);return q;}

/* Running processes (car only). */
static char*op_logs_procs(char*q){
#ifdef IA_HOST_TEST
 return op_ap(q,"processes: (not listed in host tests)\r\n");
#else
 typedef struct{U32 size,usage,pid;void*heap;U32 module,threads,parent;int prio;U32 flags;W exe[260];U32 membase,key;} PE;
 H lib=LoadLibraryW(L"toolhelp.dll"),s;PE p;int next;H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*done)(H);
 q=op_ap(q,"processes:\r\n");if(!lib)return op_ap(q,"  (toolhelp.dll missing)\r\n");
 snap=(H(*)(U32,U32))GetProcAddressW(lib,L"CreateToolhelp32Snapshot");first=(int(*)(H,void*))GetProcAddressW(lib,L"Process32First");
 more=(int(*)(H,void*))GetProcAddressW(lib,L"Process32Next");done=(int(*)(H))GetProcAddressW(lib,L"CloseToolhelp32Snapshot");
 if(!snap||!first||!more||!done||!(s=snap(2,0))||s==BAD){FreeLibrary(lib);return op_ap(q,"  (unavailable)\r\n");}
 ia_mset(&p,0,sizeof p);p.size=sizeof p;next=first(s,&p);
 while(next){q=op_ap(q,"  ");q=op_apu(q,p.pid);q=op_ap(q,"  ");q=op_apw(q,p.exe);q=op_ap(q,"\r\n");ia_mset(&p,0,sizeof p);p.size=sizeof p;next=more(s,&p);}
 done(s);FreeLibrary(lib);return q;
#endif
}

/* Copy dir\<pattern> files to the USB folder as "<prefix>-<name>". */
static U32 op_logs_copy(const W*dir,const W*pattern,const W*prefix){W pat[300],src[300],dst[300],usb[300];OP_FIND fd;H h;U32 n=0;
 ia_path(pat,dir,pattern);h=FindFirstFileW(pat,&fd);if(h==BAD)return 0;ia_path(usb,op_logs_dest,0);
 do{if(fd.attr&16||op_logs_secret(fd.name)||!op_logs_fits(fd.hi,fd.lo,8u<<20))continue;
  ia_path(src,dir,fd.name);{W*p=ia_cat(ia_cat(dst,usb),L"\\");p=ia_cat(p,prefix);p=ia_cat(p,L"-");ia_cat(p,fd.name);}
  if(CopyFileW(src,dst,0))n++;}while(FindNextFileW(h,&fd));
 FindClose(h);return n;}

/* Windows CE's own crash dumps ("... encountered a serious error"): \DiskA3\DumpFiles
 * and one level of subfolders, at most 6 files of up to 4 MB, as "Dump-<folder>-<name>". */
static U32 op_logs_copy_dumps(void){W pat[300],sub[300],src[300],dst[300],usb[300];OP_FIND fd,fe;H h,g;U32 n=0;
 U32 most=op_logs_staging?1:6;
 ia_path(usb,op_logs_dest,0);ia_path(pat,L"\\DiskA3\\DumpFiles",L"*");h=FindFirstFileW(pat,&fd);if(h==BAD)return 0;
 do{if(n>=most)break;
  if(fd.attr&16){if(ia_len(fd.name)>200)continue;ia_cat(ia_cat(sub,L"\\DiskA3\\DumpFiles\\"),fd.name);ia_path(pat,sub,L"*");   /* sub unprefixed: ia_path adds the root */g=FindFirstFileW(pat,&fe);if(g==BAD)continue;
   do{if(fe.attr&16||n>=most||!op_logs_fits(fe.hi,fe.lo,4u<<20))continue;ia_path(src,sub,fe.name);
    {W*p=ia_cat(ia_cat(dst,usb),L"\\Dump-");p=ia_cat(p,fd.name);p=ia_cat(p,L"-");ia_cat(p,fe.name);}if(CopyFileW(src,dst,0))n++;}while(FindNextFileW(g,&fe));
   FindClose(g);}
  else if(op_logs_fits(fd.hi,fd.lo,4u<<20)){ia_path(src,L"\\DiskA3\\DumpFiles",fd.name);{W*p=ia_cat(ia_cat(dst,usb),L"\\Dump-");ia_cat(p,fd.name);}if(CopyFileW(src,dst,0))n++;}
 }while(FindNextFileW(h,&fd));
 FindClose(h);return n;}

static int op_collect_logs_into(const char*setup_version,const char*reason,char*why){W usb[300],p[300];char*q=op_logs_text;U32 n=0;int st;
 static const W*dirs[]={L"\\DiskA3",IA_DIR,IA_ISV_DIR,IA_RECOVERY,IA_INBOX,L"\\DiskA\\Application",L"\\DiskA\\Application\\AV",L"\\DiskA3\\DumpFiles",0};
 static const W*pats[]={L"*.log",L"*.txt",L"*.xml",0};U32 k;
 if(!op_logs_staging&&!ia_isdir(ia_path(usb,IA_USB,0))){ia_scat(why,"no USB stick (\\DiskB) found");return 0;}
 if(!ia_mkdir(ia_path(usb,op_logs_dest,0))){ia_scat(why,op_logs_staging?"could not create \\DiskA3\\GMarket\\logstage":"could not create \\DiskB\\GMarketLogs");return 0;}
 q=op_ap(q,"G Market startup report\r\nfrom: ");q=op_ap(q,setup_version);q=op_ap(q,"\r\nreason: ");q=op_ap(q,reason);q=op_ap(q,"\r\ntick: ");q=op_apu(q,GetTickCount());q=op_ap(q,"\r\n");
 if(!op_logs_staging){ char line[320],*l=line;l=ia_scat(l,"t=");l=ia_utoa(l,GetTickCount());l=ia_scat(l," ");l=ia_scat(l,setup_version);l=ia_scat(l,": ");
   {U32 i=0;while(reason[i]&&i<240){*l++=reason[i++];}*l=0;}ia_log(ia_path(p,OP_LOGS_USB,L"history.txt"),line);}
 st=ia_isv_state();q=op_ap(q,"ISV slot (\\DiskA3\\Isv\\MatWindowsCE_ha.exe): ");q=op_ap(q,st==IA_ISV_OURS?"G Market launcher":st==IA_ISV_FOREIGN?"another program":"empty");q=op_ap(q,"\r\n");
 q=op_ap(q,"factory-mode.txt: ");q=op_ap(q,ia_factory_mode()?"present (G Market switched off)":"absent");q=op_ap(q,"\r\n");
 st=op_startup_state();q=op_ap(q,"systemCfg.xml PATH_Av: ");q=op_ap(q,st==SC_GMARKET?"G Market":st==SC_FACTORY?"factory HGaMedia":"unknown/unreadable");q=op_ap(q,"\r\n");
 q=op_ap(q,"writable.cgf: ");q=op_ap(q,ia_exists(ia_path(p,IA_WRITABLE,0))?"present":"absent");q=op_ap(q,"\r\n\r\n");
 q=op_logs_procs(q);q=op_ap(q,"\r\n");
 for(k=0;dirs[k];k++){q=op_logs_list(q,dirs[k]);q=op_ap(q,"\r\n");}
 if(!ia_write_verified(ia_path(p,op_logs_dest,L"state.txt"),op_logs_text,(U32)(q-op_logs_text))){ia_scat(why,op_logs_staging?"could not write the log stage":"could not write to the USB stick");return 0;}
 for(k=0;pats[k];k++){n+=op_logs_copy(IA_RECOVERY,pats[k],L"Recovery");n+=op_logs_copy(IA_DIR,pats[k],L"GMarket");}
 n+=op_logs_copy(IA_DIR,L"AzeraIPhone-*.bin",L"GMarket");   /* iPhone driver run records (trust/capture stages); small, no keys */
 if(!op_logs_staging)n+=op_logs_copy(IA_DIR,L"gps-feed.bin",L"GMarket");   /* 2.0.20: GPS datagrams (up to ~1.3 MB): USB only, not the cloud upload */
 n+=op_logs_copy(L"\\DiskA\\Application",L"systemCfg.xml",L"DiskA");
 n+=op_logs_copy(L"\\DiskA3",L"neon-probe.txt",L"DiskA3");
 n+=op_logs_copy_dumps();
 ia_scat(why,op_logs_staging?"staged state.txt and ":"copied state.txt and ");{char t[12];ia_utoa(t,n);ia_sappend(why,t);}ia_sappend(why,op_logs_staging?" log files in \\DiskA3\\GMarket\\logstage":" log files to \\DiskB\\GMarketLogs");return 1;}
static int op_collect_logs(const char*setup_version,const char*reason,char*why){op_logs_dest=OP_LOGS_USB;op_logs_staging=0;return op_collect_logs_into(setup_version,reason,why);}
/* Staging for the cloud upload: old staged files go first, ready.txt (the reason) last. */
static int op_collect_logs_stage(const char*setup_version,const char*reason,char*why){W pat[300],p[300];OP_FIND fd;H h;int r;
 ia_path(pat,OP_LOGS_STAGE,L"*");h=FindFirstFileW(pat,&fd);
 if(h!=BAD){do{if(!(fd.attr&16)){ia_path(p,OP_LOGS_STAGE,fd.name);ia_delete(p);}}while(FindNextFileW(h,&fd));FindClose(h);}
 op_logs_dest=OP_LOGS_STAGE;op_logs_staging=1;op_logs_budget=4u<<20;
 r=op_collect_logs_into(setup_version,reason,why);
 if(r){U32 i=0;while(reason[i]&&i<240)i++;if(!ia_write_verified(ia_path(p,OP_LOGS_STAGE,L"ready.txt"),reason,i)){ia_scat(why,"could not mark the log stage ready");r=0;}}
 op_logs_dest=OP_LOGS_USB;op_logs_staging=0;return r;}
#endif
