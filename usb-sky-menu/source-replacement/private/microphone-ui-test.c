/* Drive the normal deployed app via real CE touch messages. Emulator only. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);extern H GetForegroundWindow(void);extern int SetForegroundWindow(H);
extern int SendMessageW(H,U32,U32,U32);extern U32 GetTickCount(void);extern void Sleep(U32);
extern U32 WaitForSingleObject(H,U32);extern int GetExitCodeProcess(H,U32*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);extern int CloseHandle(H);extern void ExitThread(U32);
static H app,controller;static U32 pi[4],info[32]={0x4d555a41,1};
static U32 read(U32 field){return (U32)SendMessageW(controller,0x8401,field,0);}
static void tap(U32 x,U32 y){U32 start=GetTickCount();while(GetForegroundWindow()!=app&&GetTickCount()-start<2000){SetForegroundWindow(app);Sleep(30);}if(GetForegroundWindow()!=app)return;SendMessageW(app,0x201,1,(y<<16)|x);SendMessageW(app,0x202,0,(y<<16)|x);}
static int level(U32 peak){U32 start=GetTickCount();while(GetTickCount()-start<7000){if(read(220)&&read(221)==2&&read(224)==1&&read(229)&&read(226)==peak)return 1;Sleep(30);}return 0;}
static int stopped(void){U32 start=GetTickCount();while(read(220)&&GetTickCount()-start<12000)Sleep(30);return !read(220)&&!read(224)&&!read(229)&&!read(226)&&read(234)==0;}
static void finish(void){H f;U32 n;static const W done[]=L"\xfeffprivate microphone UI complete";
 f=CreateFileW(L("\\DiskB\\microphone-ui-info.bin"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,info,sizeof info,&n,0);FlushFileBuffers(f);CloseHandle(f);}
 f=CreateFileW(L("\\DiskB\\microphone-ui-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,done,sizeof done-2,&n,0);FlushFileBuffers(f);CloseHandle(f);}ExitThread(0);}
void CollectorEntry(void){U32 start,i,code;
 info[2]=CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi);if(!info[2])goto done;
 start=GetTickCount();while(GetTickCount()-start<12000){app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;Sleep(30);}if(!app||!controller)goto done;
 Sleep(1200);tap(552,448);Sleep(800);tap(550,190);Sleep(1200);
 info[3]=read(17)==19&&!read(220)&&read(225)==256&&!read(229);if(!info[3])goto done;
 for(i=0;i<3;i++)tap(200,337);info[4]=read(225)==64&&!read(220);
 tap(400,337);info[5]=level(2048);info[20]=read(227);info[21]=read(226);if(!info[5])goto done;Sleep(1200);
 for(i=0;i<3;i++)tap(600,337);info[6]=level(8192);info[22]=read(226);if(!info[6])goto done;Sleep(1200);
 for(i=0;i<12;i++)tap(600,337);info[7]=level(32768)&&read(228)>0;info[23]=read(226);info[24]=read(228);if(!info[7])goto done;Sleep(1200);
 tap(400,337);info[8]=stopped();if(!info[8])goto done;Sleep(800);
 tap(400,337);if(!level(32768))goto done;tap(90,448);info[9]=read(17)==0&&stopped();if(!info[9])goto done;
 tap(552,448);tap(550,190);tap(400,100);tap(400,337);Sleep(800);info[10]=read(232)==2&&read(222)==120&&!read(220)&&!read(224);if(!info[10])goto done;
 tap(726,232);info[11]=read(200)==1;Sleep(1200);tap(400,310);if(!info[11])goto done;
 tap(590,100);tap(400,337);Sleep(800);info[12]=read(232)==3&&read(222)==120&&!read(220)&&!read(224);if(!info[12])goto done;Sleep(1000);
 tap(210,100);tap(400,337);if(!level(32768))goto done;tap(400,396);info[13]=read(17)==3&&stopped();if(!info[13])goto done;
 tap(550,190);tap(400,337);info[14]=level(32768);Sleep(800);
done:
 if(app){SendMessageW(app,0x10,0,0);info[15]=WaitForSingleObject((H)pi[0],12000)==0&&GetExitCodeProcess((H)pi[0],&code)&&code==0;}
 if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);finish();}
