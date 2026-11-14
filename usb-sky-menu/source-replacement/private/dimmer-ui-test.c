/* Private queued-MIM dimmer UI fixture; no app state/paint/ring injection. */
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
static H app,controller,pi[4],dc;static U32 step=1,checks,rows,sequence,substage,last_error;static U32 records[18][27];
static U32 query(U32 i){U32 start=GetTickCount(),v;if(!controller)return 0xffffffffu;do{v=(U32)SendMessageW(controller,0x8401,i,0);if(v!=0xffffffffu)return v;Sleep(20);}while(GetTickCount()-start<2000);return v;}
static int foreground(void){U32 start=GetTickCount();do{if(GetForegroundWindow()==app)return 1;SetLastError(0);if(!SetForegroundWindow(app))last_error=GetLastError();Sleep(50);}while(GetTickCount()-start<2000);return 0;}
static int tap(U32 x,U32 y){if(!foreground())return 0;pen_tap(app,(y<<16)|x);return 1;}
static int hardware(U32 value){U32 actual=0xffffffffu;return ExtEscape(dc,0x18a95,0,0,4,(char*)&actual)>0&&actual==value;}
static int set_hardware(U32 value){return ExtEscape(dc,0x18a94,4,(const char*)&value,0,0)>0&&hardware(value);}
static int wait_level(U32 v){U32 start=GetTickCount();do{if(!foreground())return 0;if(query(45)&&!query(47)&&query(43)==v)return 1;Sleep(50);}while(GetTickCount()-start<6000);return 0;}
static int confirmed(U32 v){U32 start=GetTickCount();do{if(!foreground())return 0;if(query(76)&&!query(77)&&query(81)&&query(80)==v&&query(82)==3&&query(45)&&!query(47)&&query(43)==v)return hardware(v);Sleep(40);}while(GetTickCount()-start<6000);return 0;}
static void record(void){static const U32 indices[]={17,43,44,45,47,10,57,58,56,3,59,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86};U32 i;if(rows>=18)return;records[rows][0]=step;for(i=0;i<26;i++)records[rows][i+1]=indices[i]==59&&query(10)==5?0xffffffffu:query(indices[i]);rows++;}
static void finish(int pass){W out[5100];const W*label,*hex=L("0123456789ABCDEF");U32 n=0,i,j,k,written;H file;if(dc){if(!ReleaseDC(0,dc))pass=0;dc=0;}label=pass?L("PASS private dimmer UI"):L("FAIL private dimmer UI");out[n++]=0xfeff;while(*label)out[n++]=*label++;for(i=0;i<7;i++){U32 v=i==0?step:i==1?checks:i==2?substage:i==3?last_error:i==4?(U32)app:i==5?(U32)controller:(U32)GetForegroundWindow();out[n++]=32;for(j=0;j<8;j++)out[n++]=hex[(v>>(28-j*4))&15];}for(i=0;i<rows;i++){out[n++]=13;out[n++]=10;for(k=0;k<27;k++){for(j=0;j<8;j++)out[n++]=hex[(records[i][k]>>(28-j*4))&15];out[n++]=32;}}file=CreateFileW(L("\\DiskB\\dimmer-ui-result.txt"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){WriteFile(file,out,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}ExitThread(pass?0:9);}
static int launch(U32 level){U32 start;app=controller=0;substage=110;SetLastError(0);if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi)){last_error=GetLastError();return 0;}substage=111;start=GetTickCount();do{app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller&&query(10)==2)break;Sleep(100);}while(GetTickCount()-start<12000);if(!app||!controller||query(10)!=2)return 0;substage=112;if(!tap(540,438)||query(17)!=3||!tap(200,190)||query(17)!=9||!wait_level(level))return 0;substage=113;if(!tap(585,402)||query(17)!=11||!wait_level(level))return 0;substage=114;return query(72)==1&&query(73)==5&&!query(76);}
static int close_app(void){U32 code=259;SendMessageW(app,0x10,0,0);if(WaitForSingleObject(pi[0],6000)||!GetExitCodeProcess(pi[0],&code)||code)return 0;if(!CloseHandle(pi[1])||!CloseHandle(pi[0]))return 0;app=controller=0;return !FindWindowW(L("AzeraMenuAppWindow"),0)&&!FindWindowW(L("GMarketController-v1"),0);}
static U32 decimal(char*out,U32 value){char reverse[10];U32 n=0,i;do{reverse[n++]=(char)('0'+value%10);value/=10;}while(value);for(i=0;i<n;i++)out[i]=reverse[n-i-1];return n;}
static int command(U32 value,int reset){char out[64];const char*word=reset?" VEHICLE_RESET\n":" VEHICLE ";U32 n=decimal(out,++sequence),written=0;H f;while(*word)out[n++]=*word++;if(!reset){n+=decimal(out+n,value);out[n++]=' ';out[n++]='0';out[n++]='\n';}f=CreateFileW(L("\\DiskB\\vehicle-control.txt"),0x40000000u,3,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;{int ok=WriteFile(f,out,n,&written,0)&&written==n&&FlushFileBuffers(f);int closed=CloseHandle(f);return ok&&closed;}}
static int observe(U32 value){U32 before=query(59),start;if(!command(value,0))return 0;start=GetTickCount();while(GetTickCount()-start<6000){if(query(59)>before&&(query(3)&128)&&!query(57)&&!query(58))return 1;Sleep(40);}return 0;}
void CollectorEntry(void){U32 before,start;
 step=1;substage=101;dc=GetDC(0);if(!dc||!set_hardware(128)||!launch(128)){record();finish(0);return;}record();checks|=1;
 step=2;before=query(85);if(!tap(145,174)||!tap(295,242)||query(74)!=0||query(75)!=6||!tap(645,310)||query(74)!=1||query(75)!=5||query(76)||query(85)!=before||!hardware(128)){record();finish(0);return;}record();checks|=2;
 step=3;if(!tap(145,174)||!tap(145,310)||!confirmed(105)||query(72)!=0){record();finish(0);return;}record();checks|=4;
 step=4;if(!tap(645,174)||!tap(145,310)||!confirmed(30)||query(72)!=2){record();finish(0);return;}record();checks|=8;
 step=5;if(!observe(0)||!tap(395,174)||!tap(145,310)||!confirmed(105)||query(72)!=1){record();finish(0);return;}record();checks|=16;
 step=6;if(!observe(1)||!confirmed(30)){record();finish(0);return;}record();checks|=32;Sleep(800);
 step=7;if(!tap(714,438)||query(17)!=4||!observe(1)||!confirmed(30)||!query(76)||!tap(102,438)||query(17)!=0||!tap(540,438)||!tap(200,190)||!wait_level(30)||!query(76)||!tap(585,402)||query(17)!=11||!wait_level(30)||!query(76)){record();finish(0);return;}before=query(85);if(!observe(1)){record();finish(0);return;}Sleep(350);if(query(85)!=before||!confirmed(30)||!query(76)){record();finish(0);return;}record();checks|=64;
 step=8;Sleep(3200);if(query(76)!=1||query(82)!=4||query(43)!=30||!query(81)||query(80)!=30||query(85)!=before||!hardware(30)){record();finish(0);return;}record();checks|=128;
 step=9;if(!observe(0)||!confirmed(105)){record();finish(0);return;}record();checks|=256;
 step=10;before=query(85);if(!observe(0)||SendMessageW(controller,0x8403,0x47524d31u,1)!=1){record();finish(0);return;}start=GetTickCount();while(GetTickCount()-start<7000&&query(61)!=1)Sleep(50);Sleep(300);if(query(61)!=1||query(62)||query(63)||query(64)||query(10)!=5||query(85)!=before||query(43)!=105||!query(81)||query(80)!=105||!hardware(105)){record();finish(0);return;}record();checks|=512;
 step=11;if(!close_app()||!command(0,1)){finish(0);return;}Sleep(500);if(!launch(105)||!observe(1)||!tap(145,310)||!confirmed(30)){record();finish(0);return;}record();checks|=1024;
 step=12;before=query(85);if(!tap(395,310)||query(76)||!observe(0)){record();finish(0);return;}Sleep(300);if(query(85)!=before||!hardware(30)){record();finish(0);return;}record();checks|=2048;
 step=13;if(!tap(145,310)||!confirmed(105)){record();finish(0);return;}record();checks|=4096;
 step=14;if(!tap(540,438)||!tap(200,190)||!wait_level(105)||!tap(295,194)||query(76)||query(44)!=121||!tap(145,278)||!wait_level(121)||!hardware(121)){record();finish(0);return;}record();checks|=8192;
 step=15;before=query(85);if(!observe(1)||!observe(0)){record();finish(0);return;}Sleep(350);if(query(76)||query(85)!=before||!hardware(121)){record();finish(0);return;}record();checks|=16384;
 step=16;record();if(!close_app()||!set_hardware(128)){finish(0);return;}checks|=32768;finish(checks==65535);
}
