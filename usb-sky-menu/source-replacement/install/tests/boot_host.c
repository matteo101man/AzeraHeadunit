/* Host build of GMarketBoot: argv[1] = test root (stands in for the head unit's "\").
 * Copied as MatWindowsCE_ha.exe it runs in the ISV seat, like on the car. */
#define IA_HOST_TEST 1
#include "../boot.c"
#include <stdlib.h>
/* kernel32 toolhelp (the car uses toolhelp.dll; see ia_proc_find in boot.c) */
typedef struct{U32 size,usage,pid;void*heap;U32 module,threads,parent;int prio;U32 flags;W exe[260];} HOST_PE;   /* PROCESSENTRY32W */
extern IA_API H CreateToolhelp32Snapshot(U32,U32);
extern IA_API int Process32FirstW(H,HOST_PE*);
extern IA_API int Process32NextW(H,HOST_PE*);
int ia_proc_find(const W*exe,U32*pid){H s=CreateToolhelp32Snapshot(2,0);HOST_PE p;int next,found=0;
 if(s==BAD)return -1;ia_mset(&p,0,sizeof p);p.size=sizeof p;next=Process32FirstW(s,&p);
 while(next){if(ia_eq(p.exe,exe)){*pid=p.pid;found=1;break;}p.size=sizeof p;next=Process32NextW(s,&p);}
 CloseHandle(s);return found;}
int main(int argc,char**argv){int i;if(argc<2)return 2;for(i=0;argv[1][i]&&i<150;i++)ia_root[i]=(W)(unsigned char)argv[1][i];ia_root[i]=0;return boot_main();}
