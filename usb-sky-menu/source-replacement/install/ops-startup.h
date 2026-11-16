/* Switch the AV program UComH starts (factory HGaMedia <-> G Market).
 *
 * DiskA is made read-only at boot unless \DiskA3\writable.cgf exists. When a
 * write to DiskA fails, op_startup() creates writable.cgf, records the wanted
 * state in pending-action.txt and returns OP_RESTART; running it again after
 * the restart finishes the change and removes writable.cgf again. */
#ifndef GM_INSTALL_OPS_STARTUP_H
#define GM_INSTALL_OPS_STARTUP_H
#include "syscfg.h"
#define OP_PENDING   L"\\DiskA3\\GMarketRecovery\\pending-action.txt"
#define OP_CFGBACKUP L"\\DiskA3\\GMarketRecovery\\systemCfg.original.xml"
enum { OP_FAIL = 0, OP_DONE = 1, OP_RESTART = 2 };

static char op_cfg[4096],op_new[4200];
/* Reads systemCfg.xml; returns its length or -1. */
static int op_cfg_read(void){W p[300];return ia_read_small(ia_path(p,IA_SYSCFG,0),op_cfg,sizeof op_cfg);}
/* Current startup: SC_FACTORY, SC_GMARKET or SC_UNKNOWN. */
static int op_startup_state(void){int n=op_cfg_read();return n>0?sc_state(op_cfg,n):SC_UNKNOWN;}
/* Wanted state recorded before a restart: 0 none, else SC_FACTORY/SC_GMARKET. */
static int op_pending(int*created_flag){W p[300];char t[64];int n=ia_read_small(ia_path(p,OP_PENDING,0),t,sizeof t);
 if(created_flag)*created_flag=n>2&&t[2]=='1';if(n<1)return 0;return t[0]=='G'?SC_GMARKET:t[0]=='F'?SC_FACTORY:0;}
static int op_pending_set(int want,int created){W p[300];char t[8];t[0]=want==SC_GMARKET?'G':'F';t[1]=' ';t[2]=created?'1':'0';t[3]='\r';t[4]='\n';
 return ia_write_verified(ia_path(p,OP_PENDING,0),t,5);}
static void op_pending_clear(void){W p[300],w[300];int created=0;op_pending(&created);
 if(created)ia_delete(ia_path(w,IA_WRITABLE,0));ia_delete(ia_path(p,OP_PENDING,0));}

/* Replace systemCfg.xml with data via .gmnew/.gmold renames. 0 = DiskA not writable. */
static int op_cfg_replace(const char*data,int n,char*why){W cfg[300],nw[300],old[300];
 ia_path(cfg,IA_SYSCFG,0);ia_cat(ia_cat(nw,cfg),L".gmnew");ia_cat(ia_cat(old,cfg),L".gmold");
 ia_delete(nw);
#ifdef IA_HOST_TEST
 { W ro[300];if(ia_exists(ia_path(ro,L"\\DiskA\\readonly.flag",0))){ia_scat(why,"DiskA is read-only right now");return 0;}}   /* test stand-in for the boot-time read-only flag */
#endif
 { H f=CreateFileW(nw,0x40000000u,0,0,2,0x80,0);U32 w=0;int ok;U8 a[32];IA_SHA s;
   if(f==BAD){ia_scat(why,"DiskA is read-only right now");return 0;}
   ok=WriteFile(f,data,(U32)n,&w,0)&&w==(U32)n;if(!FlushFileBuffers(f))ok=0;CloseHandle(f);
   ia_sha_init(&s);ia_sha_add(&s,data,(U32)n);ia_sha_done(&s,a);
   if(!ok||!ia_file_is(nw,a,(U32)n)){ia_delete(nw);ia_scat(why,"DiskA did not keep the written bytes (read-only)");return 0;}
   ia_delete(old);ia_writable(cfg);
   if(!MoveFileW(cfg,old)){ia_delete(nw);ia_scat(why,"could not set the old systemCfg.xml aside");return 0;}
   if(!MoveFileW(nw,cfg)){MoveFileW(old,cfg);ia_scat(why,"could not put the new systemCfg.xml in place; old one restored");return 0;}
   if(!ia_file_is(cfg,a,(U32)n)){ia_delete(cfg);MoveFileW(old,cfg);ia_scat(why,"new systemCfg.xml failed readback; old one restored");return 0;}
   ia_delete(old);}
 return 1;}

/* Make UComH start `want` (SC_GMARKET or SC_FACTORY). */
static int op_startup(int want,char*why){int n=op_cfg_read(),state,len;W bk[300],wf[300];
 if(n<=0){ia_scat(why,"systemCfg.xml is missing or unreadable");return OP_FAIL;}
 state=sc_state(op_cfg,n);
 if(state==want){op_pending_clear();ia_scat(why,want==SC_GMARKET?"G Market already starts at boot":"factory HGaMedia already starts at boot");return OP_DONE;}
 if(state==SC_UNKNOWN){ia_scat(why,"systemCfg.xml names an unknown AV program; left unchanged");return OP_FAIL;}
 if(state==SC_FACTORY){ /* keep the exact factory file before the first change */
  ia_path(bk,OP_CFGBACKUP,0);
  if(ia_absent(bk)){if(!ia_write_verified(bk,op_cfg,(U32)n)){ia_scat(why,"could not back up systemCfg.xml");return OP_FAIL;}}
  else{static char b2[4096];int m=ia_read_small(bk,b2,sizeof b2);if(m<=0||sc_state(b2,m)!=SC_FACTORY){ia_scat(why,"existing systemCfg backup is not a factory file; kept, nothing changed");return OP_FAIL;}}}
 len=sc_with_value(op_cfg,n,want==SC_GMARKET?SC_GMARKET_VALUE:SC_FACTORY_VALUE,op_new,sizeof op_new);
 if(len<0){ia_scat(why,"could not build the new systemCfg.xml");return OP_FAIL;}
 if(op_cfg_replace(op_new,len,why)){op_pending_clear();why[0]=0;ia_scat(why,want==SC_GMARKET?"G Market will start at boot":"factory HGaMedia will start at boot");return OP_DONE;}
 { int created=0;ia_path(wf,IA_WRITABLE,0);
   if(op_pending(0)&&ia_exists(wf)){ia_sappend(why," even after the restart; nothing changed");op_pending_clear();return OP_FAIL;}
   if(ia_absent(wf)){if(!ia_write_verified(wf,"G Market setup\r\n",16)){ia_sappend(why,"; could not create writable.cgf");return OP_FAIL;}created=1;}
   if(!op_pending_set(want,created)){ia_sappend(why,"; could not record the pending change");return OP_FAIL;}
   why[0]=0;ia_scat(why,"Restart the head unit, then open Setup again to finish");return OP_RESTART;}}
#endif
