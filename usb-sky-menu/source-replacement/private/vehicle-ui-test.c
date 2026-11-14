/* Private original-ROM MIM -> reader -> worker -> rendered Vehicle-page probe. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);
extern int SetForegroundWindow(H);
extern H GetForegroundWindow(void);
extern int SendMessageW(H,U32,U32,U32);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern U32 GetTickCount(void);
extern void Sleep(U32);
static void pen_tap(H h,U32 point){U32 start=GetTickCount();while(GetForegroundWindow()!=h&&GetTickCount()-start<2000){SetForegroundWindow(h);Sleep(40);}if(GetForegroundWindow()!=h)return;SendMessageW(h,0x201,1,point);SendMessageW(h,0x202,0,point);}
extern U32 GetTickCount(void);extern void Sleep(U32);
extern U32 WaitForSingleObject(H,U32);extern int GetExitCodeProcess(H,U32*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);
extern void ExitThread(U32);
static H app,controller,pi[4];static U32 step=1,checks,sequence,rows;
static U32 records[16][13];
static U32 query(U32 index){U32 start=GetTickCount(),value;do{value=(U32)SendMessageW(controller,0x8401,index,0);if(value!=0xffffffffu)return value;Sleep(20);}while(GetTickCount()-start<2000);return value;}
static int foreground(void){U32 start=GetTickCount();do{if(GetForegroundWindow()==app)return 1;if(!SetForegroundWindow(app))return 0;Sleep(50);}while(GetTickCount()-start<2000);return GetForegroundWindow()==app;}
static void record(void){U32 i;static const U32 indices[]={51,52,53,54,55,56,57,58,59,60,3,10};if(rows>=16)return;records[rows][0]=step;for(i=0;i<12;i++)records[rows][i+1]=query(indices[i]);rows++;}
static void finish(int pass){W out[2500];const W*label=pass?L("PASS private vehicle UI"):L("FAIL private vehicle UI");const W*hex=L("0123456789ABCDEF");U32 n=0,i,j,k,written;H f;out[n++]=0xfeff;while(*label)out[n++]=*label++;out[n++]=32;
 for(j=0;j<8;j++)out[n++]=hex[(step>>(28-j*4))&15];out[n++]=32;for(j=0;j<8;j++)out[n++]=hex[(checks>>(28-j*4))&15];
 for(i=0;i<rows;i++){out[n++]=13;out[n++]=10;for(k=0;k<13;k++){for(j=0;j<8;j++)out[n++]=hex[(records[i][k]>>(28-j*4))&15];out[n++]=32;}}
 f=CreateFileW(L("\\DiskB\\vehicle-ui-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,out,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}ExitThread(pass?0:9);}
static int launch(void){U32 start;app=controller=0;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi))return 0;start=GetTickCount();do{app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller&&query(10)==2)break;Sleep(100);}while(GetTickCount()-start<12000);if(!app||!controller||query(10)!=2||!foreground())return 0;pen_tap(app,(437u<<16)|714);start=GetTickCount();while(GetTickCount()-start<4000){if(!foreground())return 0;if(query(17)==4&&query(54)==2)return 1;Sleep(50);}return 0;}
static int close_app(void){U32 exitcode=259;SendMessageW(app,0x10,0,0);if(WaitForSingleObject(pi[0],6000)!=0||!GetExitCodeProcess(pi[0],&exitcode)||exitcode)return 0;if(!CloseHandle(pi[1])||!CloseHandle(pi[0]))return 0;app=controller=0;return !FindWindowW(L("AzeraMenuAppWindow"),0)&&!FindWindowW(L("GMarketController-v1"),0);}
static U32 decimal(char*out,U32 value){char reverse[10];U32 n=0,i;do{reverse[n++]=(char)('0'+value%10);value/=10;}while(value);for(i=0;i<n;i++)out[i]=reverse[n-i-1];return n;}
static int command(U32 value,int shortened){char out[80];const char*word=shortened?" VEHICLE_SHORT ":" VEHICLE ";U32 n=0,written=0;H file;n+=decimal(out,++sequence);while(*word)out[n++]=*word++;n+=decimal(out+n,value);if(!shortened){out[n++]=' ';out[n++]='0';}out[n++]='\n';file=CreateFileW(L("\\DiskB\\vehicle-control.txt"),0x40000000u,3,0,2,0x80,0);if(file==(H)0xffffffffu)return 0;{int ok=WriteFile(file,out,n,&written,0)&&written==n&&FlushFileBuffers(file);int closed=CloseHandle(file);return ok&&closed;}}
static int reset_peer(void){char out[48];const char*word=" VEHICLE_RESET\n";U32 n=decimal(out,++sequence),written;H file;while(*word)out[n++]=*word++;file=CreateFileW(L("\\DiskB\\vehicle-control.txt"),0x40000000u,3,0,2,0x80,0);if(file==(H)0xffffffffu)return 0;{int ok=WriteFile(file,out,n,&written,0)&&written==n&&FlushFileBuffers(file);int closed=CloseHandle(file);Sleep(500);return ok&&closed;}}
static int observed(U32 value,U32 before){U32 start=GetTickCount();while(GetTickCount()-start<8000){if(!foreground())return 0;if(query(59)>before&&query(51)==1+((value>>2)&1)&&query(52)==1+(value&1)&&query(53)<=3000&&query(54)==2&&query(57)==0&&query(58)==0)return 1;Sleep(40);}return 0;}
void CollectorEntry(void){U32 i,before,revision,receipt,start;static const U32 values[]={0,1,4,5};step=1;if(!launch()){record();finish(0);return;}record();checks|=1;
 for(i=0;i<4;i++){step=10+i;before=query(59);if(!command(values[i],0)||!observed(values[i],before)){record();finish(0);return;}record();checks|=2u<<i;}
 step=20;before=query(59);revision=query(55);receipt=query(56);if(!command(0,1)){finish(0);return;}start=GetTickCount();while(query(59)<=before&&GetTickCount()-start<5000)Sleep(30);Sleep(250);if(query(59)<=before||query(55)!=revision||query(56)!=receipt||query(51)!=2||query(52)!=2){record();finish(0);return;}record();checks|=32;
 step=21;start=GetTickCount();while(GetTickCount()-start<5000&&(query(51)!=3||query(52)!=3))Sleep(50);if(query(51)!=3||query(52)!=3||query(53)<=3000||query(10)!=2||(query(3)&160)){record();finish(0);return;}record();checks|=64;
 step=22;before=query(59);if(!command(0,0)||!observed(0,before)){record();finish(0);return;}record();checks|=128;
 step=23;if(SendMessageW(controller,0x8403,0x47524d31u,1)!=1){finish(0);return;}start=GetTickCount();while(GetTickCount()-start<7000&&(query(61)!=1||query(51)!=4||query(52)!=4))Sleep(50);
 if(query(61)!=1||query(62)||query(63)||query(64)||query(51)!=4||query(52)!=4||query(10)!=5||(query(3)&160)||query(57)||query(58)){record();finish(0);return;}record();checks|=4096;
 if(!close_app()){finish(0);return;}checks|=256;
 step=24;if(!reset_peer()||!launch()){record();finish(0);return;}record();if(query(51)!=0||query(52)!=0||query(57)||query(58)){finish(0);return;}checks|=512;
 step=25;before=query(59);if(!command(5,0)||!observed(5,before)){record();finish(0);return;}record();checks|=1024;
 step=26;if(!close_app()){finish(0);return;}checks|=2048;finish(checks==8191);
}
