/* Private fixture: real registry, UI and original-DDI readback. Never deploy. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);extern H GetForegroundWindow(void);extern int SetForegroundWindow(H);extern int SendMessageW(H,U32,U32,U32);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern U32 GetTickCount(void);
extern void Sleep(U32);
static void pen_tap(H h,U32 point){U32 start=GetTickCount();while(GetForegroundWindow()!=h&&GetTickCount()-start<2000){SetForegroundWindow(h);Sleep(40);}if(GetForegroundWindow()!=h)return;SendMessageW(h,0x201,1,point);SendMessageW(h,0x202,0,point);}
extern U32 GetLastError(void);extern void SetLastError(U32);extern U32 GetTickCount(void);extern void Sleep(U32);extern U32 WaitForSingleObject(H,U32);extern int GetExitCodeProcess(H,U32*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern void ExitThread(U32);
extern H GetDC(H);extern int ReleaseDC(H,H);extern int ExtEscape(H,int,int,const char*,int,char*);
extern int RegCreateKeyExW(H,const W*,U32,W*,U32,U32,void*,H*,U32*);extern int RegQueryValueExW(H,const W*,U32*,U32*,unsigned char*,U32*);extern int RegSetValueExW(H,const W*,U32,U32,const unsigned char*,U32);extern int RegDeleteValueW(H,const W*);extern int RegFlushKey(H);extern int RegCloseKey(H);
static H app,controller,pi[4],dc;static U32 step=1,checks,rows,substage,last_error;static U32 records[20][18];
static const W*keyname=L("Software\\GMarketStandalone\\v1"),*valuename=L("ManualBrightness");
static U32 query(U32 i){if(!controller)return 0xffffffffu;U32 start=GetTickCount(),v;do{v=(U32)SendMessageW(controller,0x8401,i,0);if(v!=0xffffffffu)return v;Sleep(20);}while(GetTickCount()-start<2000);return v;}
static int foreground(void){U32 start=GetTickCount();do{if(GetForegroundWindow()==app)return 1;SetLastError(0);if(!SetForegroundWindow(app)){last_error=GetLastError();Sleep(50);}else Sleep(50);}while(GetTickCount()-start<2000);return 0;}
static int tap(U32 x,U32 y){if(!foreground())return 0;pen_tap(app,(y<<16)|x);return 1;}
static int wait_level(U32 v){U32 start=GetTickCount();do{if(!foreground())return 0;if(query(45)&&!query(47)&&query(43)==v)return 1;Sleep(50);}while(GetTickCount()-start<6000);return 0;}
static int hardware(U32 expected){U32 actual=0xffffffffu;return ExtEscape(dc,0x18a95,0,0,4,(char*)&actual)>0&&actual==expected;}
static int set_hardware(U32 value){return ExtEscape(dc,0x18a94,4,(const char*)&value,0,0)>0&&hardware(value);}
static int registry(U32 value,U32 type,U32 size,int missing){H k=0;U32 disposition,data[2];int ok,closed;data[0]=value;data[1]=0;if(RegCreateKeyExW((H)0x80000001u,keyname,0,0,0,0,0,&k,&disposition)||!k)return 0;ok=missing?RegDeleteValueW(k,valuename)==0:RegSetValueExW(k,valuename,0,type,(const unsigned char*)data,size)==0;if(ok)ok=RegFlushKey(k)==0;closed=RegCloseKey(k)==0;return ok&&closed;}
static int registry_matches(U32 value){H k=0;U32 disposition,type=0,size=4,data=0;int ok,closed;if(RegCreateKeyExW((H)0x80000001u,keyname,0,0,0,0,0,&k,&disposition)||!k)return 0;ok=RegQueryValueExW(k,valuename,0,&type,(unsigned char*)&data,&size)==0&&type==4&&size==4&&data==value;closed=RegCloseKey(k)==0;return ok&&closed;}
static void record(void){static const U32 indices[]={17,43,44,45,47,65,66,67,68,69,70,71,10,57,58,49,48};U32 i;if(rows>=20)return;records[rows][0]=step;for(i=0;i<17;i++)records[rows][i+1]=query(indices[i]);rows++;}
static void finish(int pass){W out[3600];const W*label=pass?L("PASS private brightness settings UI"):L("FAIL private brightness settings UI"),*hex=L("0123456789ABCDEF");U32 n=0,i,j,k,written;H file;if(dc){if(!ReleaseDC(0,dc))pass=0;dc=0;}label=pass?L("PASS private brightness settings UI"):L("FAIL private brightness settings UI");out[n++]=0xfeff;while(*label)out[n++]=*label++;for(i=0;i<7;i++){U32 v=i==0?step:i==1?checks:i==2?substage:i==3?last_error:i==4?(U32)app:i==5?(U32)controller:(U32)GetForegroundWindow();out[n++]=32;for(j=0;j<8;j++)out[n++]=hex[(v>>(28-j*4))&15];}for(i=0;i<rows;i++){out[n++]=13;out[n++]=10;for(k=0;k<18;k++){for(j=0;j<8;j++)out[n++]=hex[(records[i][k]>>(28-j*4))&15];out[n++]=32;}}file=CreateFileW(L("\\DiskB\\brightness-settings-result.txt"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){WriteFile(file,out,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}ExitThread(pass?0:9);}
static int launch(void){U32 start;app=controller=0;substage=110;SetLastError(0);if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi)){last_error=GetLastError();return 0;}substage=111;start=GetTickCount();do{app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;Sleep(100);}while(GetTickCount()-start<10000);if(!app||!controller){last_error=GetLastError();return 0;}substage=112;if(!tap(540,438))return 0;start=GetTickCount();while(query(17)!=3&&GetTickCount()-start<2000)Sleep(50);if(query(17)!=3)return 0;substage=113;if(!tap(200,190))return 0;start=GetTickCount();while(query(17)!=9&&GetTickCount()-start<2000)Sleep(50);if(query(17)!=9||query(10)!=0)return 0;substage=114;if(!wait_level(128))return 0;substage=115;last_error=0;return 1;}
static int close_app(void){U32 code=259;SendMessageW(app,0x10,0,0);if(WaitForSingleObject(pi[0],6000)||!GetExitCodeProcess(pi[0],&code)||code)return 0;if(!CloseHandle(pi[1])||!CloseHandle(pi[0]))return 0;app=controller=0;return !FindWindowW(L("AzeraMenuAppWindow"),0)&&!FindWindowW(L("GMarketController-v1"),0);}
void CollectorEntry(void){U32 i;static const U32 types[]={4,1,4,4,4},sizes[]={4,4,3,8,4},values[]={128,128,128,128,256};
 step=1;substage=101;dc=GetDC(0);if(!dc){last_error=GetLastError();record();finish(0);return;}substage=102;if(!registry(77,4,4,0)){last_error=GetLastError();record();finish(0);return;}substage=103;if(!set_hardware(128)){last_error=GetLastError();record();finish(0);return;}if(!launch()){record();finish(0);return;}record();checks|=1;
 step=2;if(!tap(200,402)||query(17)!=10||!query(65)||query(66)!=77||!hardware(128)){record();finish(0);return;}record();checks|=2;
 step=3;if(!tap(400,386)||!tap(300,194)||query(44)!=144||!tap(585,278)||!wait_level(128)||!registry_matches(77)||!hardware(128)){record();finish(0);return;}record();checks|=4;
 step=4;if(!tap(200,402)||!tap(200,194)||!query(65)||query(66)!=128||query(68)!=1||!registry_matches(128)||!hardware(128)){record();finish(0);return;}record();checks|=8;Sleep(1200);
 step=5;if(!tap(400,386)||!tap(300,194)||!tap(200,278)||!wait_level(144)||!hardware(144)){record();finish(0);return;}record();checks|=16;
 step=6;if(!tap(200,402)||!tap(585,194)||query(17)!=9||query(44)!=128||query(43)!=144||!hardware(144)){record();finish(0);return;}record();checks|=32;
 step=7;if(!tap(200,278)||!wait_level(128)||!hardware(128)){record();finish(0);return;}record();checks|=64;
 step=8;if(!close_app()||!launch()||!tap(200,402)||!query(65)||query(66)!=128||!registry_matches(128)||!hardware(128)){record();finish(0);return;}record();checks|=128;
 for(i=0;i<5;i++){step=90+i;if(!registry(values[i],types[i],sizes[i],i==0)||!tap(400,258)||query(65)||query(69)||query(68)!=2||!query(67)||!hardware(128)){record();finish(0);return;}if(!tap(585,194)||query(17)!=10||query(70)!=5||!hardware(128)){record();finish(0);return;}record();}checks|=256;
 step=100;if(!registry(77,4,4,0)||!tap(400,258)||!query(65)||query(66)!=77||!hardware(128)){record();finish(0);return;}record();if(!close_app()||!registry_matches(77)||!hardware(128)){finish(0);return;}checks|=512;finish(checks==1023);
}
