/* Private original-ROM filesystem/touch proof. Never deployed to the car. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct{U32 attr,time[6],high,low,oid;W name[260];} FIND;
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);extern H GetForegroundWindow(void);extern int SetForegroundWindow(H);
extern int SendMessageW(H,U32,U32,U32);extern U32 GetTickCount(void);extern void Sleep(U32);
extern U32 WaitForSingleObject(H,U32);extern int GetExitCodeProcess(H,U32*);
extern H FindFirstFileW(const W*,FIND*);extern int FindNextFileW(H,FIND*);extern int FindClose(H);
extern int RemoveDirectoryW(const W*);extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern int MoveFileW(const W*,const W*);extern void ExitThread(U32);
static H app,controller;static U32 pi[4],info[32]={0x53535a41,1},names[150],values[150];
static U32 hash(const W*s){U32 h=2166136261u;while(*s)h=(h^*s++)*16777619u;return h;}
static U32 read(U32 field){return (U32)SendMessageW(controller,0x8401,field,0);}
static void tap(U32 x,U32 y){U32 start=GetTickCount();while(GetForegroundWindow()!=app&&GetTickCount()-start<2000){SetForegroundWindow(app);Sleep(30);}if(GetForegroundWindow()!=app)return;SendMessageW(app,0x201,1,(y<<16)|x);SendMessageW(app,0x202,0,(y<<16)|x);}
static int wait(void){U32 start=GetTickCount();while(read(120)&&GetTickCount()-start<12000)Sleep(30);return !read(120);}
static int open(const W*name){U32 h=hash(name),step,i;for(step=0;step<40;step++){for(i=0;i<4;i++)if(read(190+i)==h){tap(100,120+i*56);return wait();}tap(650,350);if(!wait())return 0;}return 0;}
static void finish(void){H f;U32 n;const W done[]={0xfeff,'P','A','S','S',' ','p','r','i','v','a','t','e',' ','s','t','o','r','a','g','e',' ','U','I'};
 f=CreateFileW(L("\\DiskB\\storage-ui-info.bin"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,info,sizeof info,&n,0);FlushFileBuffers(f);CloseHandle(f);}
 f=CreateFileW(L("\\DiskB\\storage-ui-result.tmp"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,done,sizeof done,&n,0);FlushFileBuffers(f);CloseHandle(f);MoveFileW(L("\\DiskB\\storage-ui-result.tmp"),L("\\DiskB\\storage-ui-result.txt"));}ExitThread(0);}
void CollectorEntry(void){U32 start,n=0,i,code;FIND item;H find;
 find=FindFirstFileW(L("\\DiskB\\Library\\*"),&item);if(find==(H)0xffffffffu)goto done;
 do{if(item.name[0]=='.'||(item.attr&0x410))continue;if(n>=150)break;names[n]=hash(item.name);values[n]=(item.name[5]-'0')*1000+(item.name[6]-'0')*100+(item.name[7]-'0')*10+item.name[8]-'0';n++;}while(FindNextFileW(find,&item));info[2]=FindClose(find)&&n==150;if(!info[2])goto done;
 info[3]=CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi);if(!info[3])goto done;
 start=GetTickCount();while(GetTickCount()-start<12000){app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;Sleep(30);}if(!app||!controller)goto done;
 Sleep(1200);tap(400,448);Sleep(1200);tap(552,448);Sleep(1600);tap(230,448);Sleep(1600);tap(585,190);if(!wait())goto done;info[4]=read(17)==13&&read(121)==1;
 info[5]=open(L("Library"))&&read(121)==1&&read(122)==64&&read(127)==0&&read(129)==1&&read(190)==names[0];if(!info[5])goto done;Sleep(1500);
 for(i=0;i<16;i++){tap(650,350);if(!wait())goto done;}info[6]=read(127)==64&&read(128)==0&&read(122)==64&&read(190)==names[64];if(!info[6])goto done;Sleep(1800);
 for(i=0;i<16;i++){tap(650,350);if(!wait())goto done;}info[7]=read(127)==128&&read(122)==22&&read(129)==0&&read(190)==names[128];if(!info[7])goto done;Sleep(1500);
 for(i=0;i<5;i++)tap(650,350);info[8]=read(128)==5&&read(190)==names[148]&&read(191)==names[149]&&read(192)==0;tap(650,350);info[9]=read(128)==5;
 for(i=0;i<6;i++){tap(450,350);if(!wait())goto done;}info[10]=read(127)==64&&read(128)==15&&read(190)==names[124];
 tap(100,120);if(!wait())goto done;info[11]=read(121)==1&&read(124)==1&&read(125)==4&&read(126)==values[124];Sleep(1500);
 tap(50,350);if(!wait())goto done;info[12]=read(127)==0&&read(124)==0&&read(190)==names[0];
 tap(50,350);if(!wait())goto done;info[13]=open(L("Empty"))&&read(121)==1&&read(122)==0;Sleep(1500);
 info[14]=RemoveDirectoryW(L("\\DiskB\\Empty"));tap(250,350);if(!wait())goto done;info[15]=read(121)==0&&read(123)!=0;Sleep(1500);
 tap(400,140);info[18]=read(200)==1;Sleep(1200);tap(400,310);info[19]=read(200)==0;
 tap(50,350);if(!wait())goto done;info[16]=read(121)==1;
 tap(250,350);
done:
 if(app){SendMessageW(app,0x10,0,0);info[17]=WaitForSingleObject((H)pi[0],10000)==0&&GetExitCodeProcess((H)pi[0],&code)&&code==0;}
 if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);finish();}
