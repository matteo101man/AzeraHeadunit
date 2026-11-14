/* Private original-ROM MIM -> worker -> mode coordinator -> radio -> rendered home-page probe. */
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
static U32 records[16][12];
static U32 render_records[16][8];
static U32 query(U32 index){U32 start=GetTickCount(),value;do{value=(U32)SendMessageW(controller,0x8401,index,0);if(value!=0xffffffffu||index==115)return value;Sleep(20);}while(GetTickCount()-start<2000);return value;}
static int foreground(void){U32 start=GetTickCount();do{if(GetForegroundWindow()==app)return 1;if(!SetForegroundWindow(app))return 0;Sleep(50);}while(GetTickCount()-start<2000);return GetForegroundWindow()==app;}
static int rendered(U32 band,U32 frequency){U32 start=GetTickCount();while(GetTickCount()-start<3000){if(query(17)==17&&query(202)==1&&query(203)==1&&query(204)==band&&query(205)==frequency){Sleep(800);return 1;}foreground();Sleep(40);}return 0;}
static void record(void){U32 i;if(rows>=16)return;records[rows][0]=step;for(i=0;i<10;i++)records[rows][i+1]=query(110+i);records[rows][11]=query(10);render_records[rows][0]=step;render_records[rows][1]=query(17);for(i=0;i<6;i++)render_records[rows][i+2]=query(202+i);rows++;}
static void finish(int pass){W out[2500];const W*label=pass?L("PASS private radio UI"):L("FAIL private radio UI");const W*hex=L("0123456789ABCDEF");U32 n=0,i,j,k,written;H f;out[n++]=0xfeff;while(*label)out[n++]=*label++;out[n++]=32;
 for(j=0;j<8;j++)out[n++]=hex[(step>>(28-j*4))&15];out[n++]=32;for(j=0;j<8;j++)out[n++]=hex[(checks>>(28-j*4))&15];
 for(i=0;i<rows;i++){out[n++]=13;out[n++]=10;for(k=0;k<12;k++){for(j=0;j<8;j++)out[n++]=hex[(records[i][k]>>(28-j*4))&15];out[n++]=32;}}
 f=CreateFileW(L("\\DiskB\\radio-ui-render-info.bin"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,render_records,rows*sizeof render_records[0],&written,0);FlushFileBuffers(f);CloseHandle(f);}
 f=CreateFileW(L("\\DiskB\\radio-ui-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,out,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}ExitThread(pass?0:9);}
static int launch(void){U32 start;app=controller=0;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi))return 0;start=GetTickCount();do{app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller&&query(10)==2)break;Sleep(100);}while(GetTickCount()-start<12000);return app&&controller&&query(10)==2&&foreground();}
static int close_app(void){U32 exitcode=259;SendMessageW(app,0x10,0,0);if(WaitForSingleObject(pi[0],6000)!=0||!GetExitCodeProcess(pi[0],&exitcode)||exitcode)return 0;if(!CloseHandle(pi[1])||!CloseHandle(pi[0]))return 0;app=controller=0;return !FindWindowW(L("AzeraMenuAppWindow"),0)&&!FindWindowW(L("GMarketController-v1"),0);}
static U32 decimal(char*out,U32 value){char reverse[10];U32 n=0,i;do{reverse[n++]=(char)('0'+value%10);value/=10;}while(value);for(i=0;i<n;i++)out[i]=reverse[n-i-1];return n;}
static int control(const char*word,U32 value,int has_value){char out[64];U32 n=0,written=0;H file;n+=decimal(out,++sequence);out[n++]=' ';while(*word)out[n++]=*word++;if(has_value){out[n++]=' ';n+=decimal(out+n,value);}out[n++]='\n';
 file=CreateFileW(L("\\DiskB\\radio-control.txt"),0x40000000u,3,0,2,0x80,0);if(file==(H)0xffffffffu)return 0;{int ok=WriteFile(file,out,n,&written,0)&&written==n&&FlushFileBuffers(file);int closed=CloseHandle(file);Sleep(250);return ok&&closed;}}
void CollectorEntry(void){U32 start,last=0;step=1;if(!launch()){record();finish(0);return;}record();checks|=1;
 /* Source-on until the worker's own boot/status gates admit ModeStart. */
 step=10;start=GetTickCount();
 while(GetTickCount()-start<15000&&query(111)!=1){if(GetTickCount()-last>=700){if(!control("RSOURCE",0x81,1)){finish(0);return;}last=GetTickCount();}Sleep(40);}
 if(query(111)!=1||query(110)!=3||query(112)!=0x81||query(113)!=9155||query(115)!=0x81||query(119)!=8750||!foreground()){record();finish(0);return;}record();checks|=2;
 step=11;pen_tap(app,(318u<<16)|700u);start=GetTickCount();
 while(GetTickCount()-start<2500&&!(query(114)==10&&query(113)==9175)){foreground();Sleep(30);}
 if(query(114)!=10||query(113)!=9175||query(117)!=3){record();finish(0);return;}record();checks|=4;Sleep(400);
 step=12;start=GetTickCount();while(GetTickCount()-start<4500){foreground();if(query(111)!=1)break;Sleep(100);}
 if(query(111)!=1||query(110)!=3||query(113)!=9175||query(115)!=0x81){record();finish(0);return;}record();checks|=8;
 step=13;pen_tap(app,(437u<<16)|254u);Sleep(300);if(query(17)!=1){record();finish(0);return;}
 pen_tap(app,(109u<<16)|585u);start=GetTickCount();while(GetTickCount()-start<2000&&query(17)!=17){foreground();Sleep(50);}
 if(query(17)!=17){record();finish(0);return;}foreground();Sleep(400);
 pen_tap(app,(250u<<16)|200u);start=GetTickCount();while(GetTickCount()-start<2500&&!(query(114)==10&&query(113)==9155&&query(117)==2)){foreground();Sleep(30);}
 if(query(114)!=10||query(113)!=9155||query(117)!=2||!rendered(0x81,9155)){record();finish(0);return;}checks|=512;record();
 pen_tap(app,(178u<<16)|145u);start=GetTickCount();while(GetTickCount()-start<4000&&!(query(111)==1&&query(112)==0x71&&query(114)==10)){foreground();Sleep(30);}
 if(query(111)!=1||query(112)!=0x71||query(113)!=730||!rendered(0x71,730)){record();finish(0);return;}checks|=1024;record();
 pen_tap(app,(178u<<16)|655u);start=GetTickCount();while(GetTickCount()-start<4000&&!(query(111)==1&&query(112)==0x82&&query(114)==10)){foreground();Sleep(30);}
 if(query(111)!=1||query(112)!=0x82||query(113)!=9155||!rendered(0x82,9155)){record();finish(0);return;}checks|=2048;record();
 pen_tap(app,(178u<<16)|400u);start=GetTickCount();while(GetTickCount()-start<4000&&!(query(111)==1&&query(112)==0x81&&query(114)==10)){foreground();Sleep(30);}
 if(query(111)!=1||query(112)!=0x81||query(113)!=9155||!rendered(0x81,9155)){record();finish(0);return;}checks|=4096;record();
 pen_tap(app,(385u<<16)|200u);if(query(17)!=12){record();finish(0);return;}foreground();Sleep(400);
 pen_tap(app,(211u<<16)|205u);start=GetTickCount();while(GetTickCount()-start<2500&&!(query(117)==5&&query(114)==10&&query(113)==8790)){foreground();Sleep(30);}
 if(query(117)!=5||query(114)!=10||query(113)!=8790||query(111)!=1){record();finish(0);return;}record();checks|=16;foreground();Sleep(600);
 step=14;pen_tap(app,(366u<<16)|205u);Sleep(200);pen_tap(app,(129u<<16)|205u);
 start=GetTickCount();while(GetTickCount()-start<2500&&!(query(117)==4&&query(114)==10&&query(119)==8790)){foreground();Sleep(30);}
 if(query(117)!=4||query(114)!=10||query(119)!=8790||query(111)!=1){record();finish(0);return;}record();checks|=32;foreground();Sleep(700);
 step=15;if(!control("RSOURCE",0xa5,1)){finish(0);return;}start=GetTickCount();while(GetTickCount()-start<2000&&query(110)!=5){foreground();Sleep(40);}
 if(query(115)!=0x81||query(110)!=5||query(111)!=0){record();finish(0);return;}record();checks|=64;
 step=16;if(!control("RPOWEROFF",0,0)){finish(0);return;}start=GetTickCount();while(GetTickCount()-start<3000&&query(115)!=0){foreground();Sleep(40);}foreground();Sleep(700);
 if(query(115)!=0||query(111)!=0||query(10)!=2){record();finish(0);return;}record();checks|=128;
 step=17;if(!close_app()){finish(0);return;}checks|=256;finish(checks==8191);
}
