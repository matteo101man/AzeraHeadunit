/* Private normal-app phone UI admission fixture. The advertised endpoint below
 * is deliberately NOT a managed Bluetooth service and never drives a phone. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct{U32 tag,bytes;const void*data;} CD;
typedef struct{U32 magic,version,bytes,sequence,operation,argument;} REQUEST;
typedef struct{U32 style;void*proc;int cls,win;H inst,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct{H window;U32 message,wp,lp,time;int x,y;} MSG;
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);extern H GetForegroundWindow(void);extern int SetForegroundWindow(H);
extern int SendMessageW(H,U32,U32,U32);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern U32 GetTickCount(void);
extern void Sleep(U32);
static void pen_tap(H h,U32 point){U32 start=GetTickCount();while(GetForegroundWindow()!=h&&GetTickCount()-start<2000){SetForegroundWindow(h);Sleep(40);}if(GetForegroundWindow()!=h)return;SendMessageW(h,0x201,1,point);SendMessageW(h,0x202,0,point);}extern int PostMessageW(H,U32,U32,U32);
extern U32 GetTickCount(void);extern void Sleep(U32);extern U32 WaitForSingleObject(H,U32);
extern int GetExitCodeProcess(H,U32*);extern int CloseHandle(H);extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern H GetModuleHandleW(const W*);extern int RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);extern int DestroyWindow(H);extern void PostQuitMessage(int);
extern int GetMessageW(MSG*,H,U32,U32);extern int TranslateMessage(const MSG*);extern int DispatchMessageW(const MSG*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);
extern void ExitThread(U32);
static H app,controller,control,peer,process[4];
static U32 step,checks,queries,mutations,call_state=255,slow,rows,records[14][15];
static U32 query(U32 field){U32 start=GetTickCount(),v;do{v=(U32)SendMessageW(controller,0x8401,field,0);if(v!=0xffffffffu)return v;Sleep(20);}while(GetTickCount()-start<2000);return v;}
static int tap(U32 x,U32 y){U32 start=GetTickCount();while(GetForegroundWindow()!=app&&GetTickCount()-start<2000){SetForegroundWindow(app);Sleep(40);}if(GetForegroundWindow()!=app)return 0;pen_tap(app,(y<<16)|x);return 1;}
static int ready_zero(void){return query(57)==0&&query(58)==0&&query(97)==0;}
static int page(U32 wanted){U32 start=GetTickCount();do{if(query(17)==2&&query(87)==1&&query(88)==wanted)return ready_zero();Sleep(30);}while(GetTickCount()-start<3000);return 0;}
static int settled(void){U32 start=GetTickCount();do{if(!query(90)&&!query(91))return 1;Sleep(30);}while(GetTickCount()-start<5000);return 0;}
static int open_page(U32 wanted){U32 x=wanted==0||wanted==2?585:200,y=wanted==2||wanted==3?190:108;return tap(406,438)&&query(17)==2&&!query(87)&&tap(x,y)&&page(wanted);}
static int wait_call(void){U32 start=GetTickCount();do{if(query(93)&&!query(90))return ready_zero();Sleep(30);}while(GetTickCount()-start<4500);return 0;}
static void record(void){static const U32 fields[]={17,87,88,89,90,91,93,95,96,97,57,58};U32 i;if(rows>=14)return;records[rows][0]=step;for(i=0;i<12;i++)records[rows][i+1]=query(fields[i]);records[rows][13]=queries;records[rows][14]=mutations;rows++;}
static int peer_proc(H h,U32 m,U32 w,U32 l){
 if(m==0x4a){const CD*cd=(const CD*)l;const REQUEST*r;
  if(!cd||!cd->data||cd->bytes<24)return 2;r=(const REQUEST*)cd->data;
  if(r->magic!=0x41425431u||r->version!=1||r->bytes!=cd->bytes)return 2;
  if(r->operation==0&&cd->bytes==24){queries++;return 0x40000001u;}
  if(r->operation==6&&cd->bytes==24){U32 value=0;queries++;if(slow)Sleep(slow);
   if(r->argument==0||r->argument==1||r->argument==5||r->argument==6||r->argument==8)value=1;
   else if(r->argument==2)value=call_state;else if(r->argument==10)value=0x010203;
   else if(r->argument==18)value=1234;else if(r->argument==21)value=call_state==255?0:1;
   else if(r->argument==100)value=0x656550; /* "Pee": synthetic friendly name. */
   else if(r->argument==101)value=0x72;
   else if(r->argument>=200&&r->argument<=203)value=0x313030;
   return 0x40000000u|value;
  }
  mutations++;return 1;
 }
 return DefWindowProcW(h,m,w,l);
}
static int control_proc(H h,U32 m,U32 w,U32 l){
 if(m==0x8501){if(peer)return 0;peer=CreateWindowExW(0,L("AzeraBtOwnerBridge1"),L("AzeraBtOwnerBridge1"),0,0,0,0,0,0,0,GetModuleHandleW(0),0);return peer!=0;}
 if(m==0x8502){call_state=w;slow=l;return 1;}
 if(m==0x10){if(peer){DestroyWindow(peer);peer=0;}DestroyWindow(h);return 0;}
 if(m==2){PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);
}
static void finish(int pass){W out[2200];const W*label=pass?L("PASS private standalone phone UI"):L("FAIL private standalone phone UI"),*hex=L("0123456789ABCDEF");U32 n=0,i,j,k,written;H f;
 out[n++]=0xfeff;while(*label)out[n++]=*label++;for(i=0;i<4;i++){U32 v=i==0?step:i==1?checks:i==2?queries:mutations;out[n++]=32;for(j=0;j<8;j++)out[n++]=hex[(v>>(28-4*j))&15];}
 for(i=0;i<rows;i++){out[n++]=13;out[n++]=10;for(k=0;k<15;k++){for(j=0;j<8;j++)out[n++]=hex[(records[i][k]>>(28-4*j))&15];out[n++]=32;}}
 f=CreateFileW(L("\\DiskB\\phone-ui-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,out,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}
 PostMessageW(control,0x10,0,0);
}
#define CHECK(bit,condition) do{if(!(condition)){record();finish(0);return 9;}record();checks|=(bit);}while(0)
static U32 drive(void*unused){U32 start,last_sequence,exit_code,before;(void)unused;
 step=1;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,process)){finish(0);return 9;}
 start=GetTickCount();do{app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller)break;Sleep(40);}while(GetTickCount()-start<8000);
 CHECK(1,app&&controller&&query(10)==0&&ready_zero());last_sequence=query(7);
 step=2;CHECK(2,open_page(1)&&settled()&&!query(89)&&!queries&&!mutations);
 step=3;CHECK(4,open_page(0)&&tap(280,328)&&tap(685,285)&&settled()&&query(7)==last_sequence&&!mutations);
 step=4;CHECK(8,open_page(2)&&settled()&&tap(270,244)&&tap(352,244)&&tap(434,244)&&query(95)==3&&tap(560,244)&&settled()&&!mutations&&query(7)==last_sequence);
 step=5;CHECK(16,open_page(3)&&settled()&&!query(96)&&!mutations);
 step=6;CHECK(32,tap(540,438)&&query(17)==3&&!query(87)&&tap(102,438)&&query(17)==0&&ready_zero());
 step=7;CHECK(64,SendMessageW(control,0x8501,0,0)&&open_page(2)&&wait_call()&&queries>0&&query(89)&&query(95)==3&&tap(560,244)&&settled()&&!mutations);
 step=8;CHECK(128,SendMessageW(control,0x8502,4,0)&&open_page(2)&&wait_call()&&tap(710,244)&&tap(560,282)&&settled()&&!mutations);
 step=9;CHECK(256,SendMessageW(control,0x8502,0,0)&&open_page(2)&&wait_call()&&tap(270,244)&&tap(560,320)&&tap(710,320)&&settled()&&!mutations);
 step=10;CHECK(512,open_page(1)&&settled()&&tap(485,320)&&tap(265,380)&&tap(525,380)&&settled()&&!mutations&&ready_zero());
 step=11;before=queries;SendMessageW(control,0x8502,255,150);if(!open_page(2)){record();finish(0);return 9;}
 start=GetTickCount();while(GetTickCount()-start<3500&&(!query(90)||queries==before))Sleep(20);
 if(!query(90)||queries==before){record();finish(0);return 9;}record();SendMessageW(app,0x10,0,0);
 if(WaitForSingleObject(process[0],8000)!=0||!GetExitCodeProcess(process[0],&exit_code)||exit_code||FindWindowW(L("AzeraMenuAppWindow"),0)||mutations){finish(0);return 9;}
 if(!CloseHandle(process[0])||!CloseHandle(process[1])){finish(0);return 9;}process[0]=process[1]=0;checks|=1024;
 finish(checks==2047);return checks==2047?0:9;
}
void CollectorEntry(void){WC c={0};MSG message={0};H thread;
 c.inst=GetModuleHandleW(0);c.proc=(void*)peer_proc;c.name=L("AzeraBtOwnerBridge1");if(!RegisterClassW(&c)){ExitThread(2);return;}
 c.proc=(void*)control_proc;c.name=L("GMPhoneAdmissionProbe");if(!RegisterClassW(&c)){ExitThread(2);return;}
 control=CreateWindowExW(0,c.name,c.name,0,0,0,0,0,0,0,c.inst,0);if(!control){ExitThread(2);return;}
 thread=CreateThread(0,0,drive,0,0,0);if(!thread){DestroyWindow(control);ExitThread(2);return;}
 while(GetMessageW(&message,0,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
 if(WaitForSingleObject(thread,5000)!=0||!CloseHandle(thread)){ExitThread(3);return;}ExitThread(checks==2047?0:9);
}
