/* EMULATOR-ONLY probe: sits in PATH_Av for GMarketBoot.exe, launches G Market
 * with /ucomh-media and reads its Media-endpoint scalars (controller 0x8401,
 * ids 130..137). The original UComH_New.exe is the only controller. Never deploy. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);
extern int SendMessageW(H,U32,U32,U32);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern void ExitThread(U32);
static H controller;static U32 step,checks,rows,records[8][12];
static W args[]={'/','u','c','o','m','h','-','m','e','d','i','a',0};
static U32 query(U32 i){return (U32)SendMessageW(controller,0x8401,i,0);}
static void record(void){U32 i;if(rows>=8)return;records[rows][0]=step;for(i=0;i<8;i++)records[rows][i+1]=query(130+i);
 records[rows][9]=query(10);records[rows][10]=query(11);records[rows][11]=FindWindowW(L("GMarketMedia-v1"),0)!=0;rows++;}
static int wait_for(U32 id,U32 want,U32 ms,int exact){U32 start=GetTickCount();
 while(GetTickCount()-start<ms){U32 v=query(id);if(v!=0xffffffffu&&(exact?v==want:v>=want))return 1;Sleep(100);}return 0;}
static void finish(int pass){W out[1200];const W*label=pass?L("PASS private ucomh media"):L("FAIL private ucomh media");const W*hex=L("0123456789ABCDEF");U32 n=0,i,j,k,written;H f;
 out[n++]=0xfeff;while(*label)out[n++]=*label++;out[n++]=32;
 for(j=0;j<8;j++)out[n++]=hex[(step>>(28-j*4))&15];out[n++]=32;for(j=0;j<8;j++)out[n++]=hex[(checks>>(28-j*4))&15];
 for(i=0;i<rows;i++){out[n++]=13;out[n++]=10;for(k=0;k<12;k++){for(j=0;j<8;j++)out[n++]=hex[(records[i][k]>>(28-j*4))&15];out[n++]=32;}}
 f=CreateFileW(L("\\DiskA\\__gmarket_media\\ucomh-media-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(H)0xffffffffu){WriteFile(f,out,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}
 ExitThread(pass?0:9);}
void CollectorEntry(void){U32 pi[4]={0,0,0,0},start;
 step=1;if(FindWindowW(L("GMarketMedia-v1"),0)){finish(0);return;}checks|=1;
 step=2;if(!FindWindowW(L("UComH"),0)){finish(0);return;}checks|=2;
 step=3;if(!CreateProcessW(L("\\DiskA\\__gmarket_media\\GMarket.exe"),args,0,0,0,0,0,0,0,pi)){finish(0);return;}checks|=4;
 step=4;start=GetTickCount();while(!(controller=FindWindowW(L("GMarketController-v1"),0))&&GetTickCount()-start<30000)Sleep(100);
 if(!controller){finish(0);return;}checks|=8;
 step=5;if(!wait_for(130,3,30000,1)){record();finish(0);return;}checks|=16;record();   /* GM_UM_READY */
 step=6;if(!wait_for(136,3,15000,1)){record();finish(0);return;}checks|=32;record();   /* GM_RADIO_READY via UComH */
 step=7;if(!wait_for(133,1,90000,0)){record();finish(0);return;}checks|=64;record();   /* display ACK (host RADIO) */
 step=8;if(wait_for(133,2,30000,0))checks|=128;record();                             /* second ACK (host NAVI), optional */
 step=9;if(!FindWindowW(L("GMarketMedia-v1"),0)||query(130)!=3){record();finish(0);return;}checks|=256;record();
 finish(1);
}
