/* Original-ROM Sound page proof. Only the private UART peer supplies hardware. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern int SendMessageW(H,U32,U32,U32);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern U32 WaitForSingleObject(H,U32);
extern int GetExitCodeProcess(H,U32*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int MoveFileW(const W*,const W*);
extern void ExitThread(U32);
static H app,controller;static U32 pi[4],sequence,info[32]={0x44535a41,1};
static U32 read(U32 field){return (U32)SendMessageW(controller,0x8401,field,0);}
static int until(U32 field,U32 value,U32 timeout){U32 start=GetTickCount();while(GetTickCount()-start<timeout){if(read(field)==value)return 1;Sleep(30);}return 0;}
static void tap(unsigned x,unsigned y){U32 start=GetTickCount();while(GetForegroundWindow()!=app&&GetTickCount()-start<2000){SetForegroundWindow(app);Sleep(30);}if(GetForegroundWindow()!=app)return;
 SendMessageW(app,0x201,1,(y<<16)|x);SendMessageW(app,0x202,0,(y<<16)|x);}
static U32 decimal(char*out,U32 value){char reverse[12];U32 n=0,i;do{reverse[n++]=(char)('0'+value%10);value/=10;}while(value);for(i=0;i<n;i++)out[i]=reverse[n-i-1];return n;}
static int control(const char*word,U32 value){char out[64];U32 n=0,written;H file;n+=decimal(out,++sequence);out[n++]=' ';while(*word)out[n++]=*word++;out[n++]=' ';n+=decimal(out+n,value);out[n++]='\n';
 file=CreateFileW(L("\\DiskB\\radio-control.txt"),0x40000000u,3,0,2,0x80,0);if(file==(H)0xffffffffu)return 0;
 {int ok=WriteFile(file,out,n,&written,0)&&written==n&&FlushFileBuffers(file);if(!CloseHandle(file))ok=0;Sleep(250);return ok;}}
static void finish(void){H file;U32 written;const W done[]={0xfeff,'P','A','S','S',' ','p','r','i','v','a','t','e',' ','s','o','u','n','d',' ','U','I'};
 file=CreateFileW(L("\\DiskB\\sound-ui-info.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){WriteFile(file,info,sizeof info,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 file=CreateFileW(L("\\DiskB\\sound-ui-result.tmp"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){WriteFile(file,done,sizeof done,&written,0);FlushFileBuffers(file);CloseHandle(file);MoveFileW(L("\\DiskB\\sound-ui-result.tmp"),L("\\DiskB\\sound-ui-result.txt"));}ExitThread(0);}
void CollectorEntry(void){U32 start,last=0,code;
 info[2]=CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi);if(!info[2])goto done;
 start=GetTickCount();while(GetTickCount()-start<12000){app=FindWindowW(L("AzeraMenuAppWindow"),0);controller=FindWindowW(L("GMarketController-v1"),0);if(app&&controller&&read(10)==2)break;Sleep(60);}if(!app||!controller)goto done;
 info[3]=read(10)==2;start=GetTickCount();while(GetTickCount()-start<15000&&read(181)!=1){if(GetTickCount()-last>=700){control("RSOURCE",0x81);last=GetTickCount();}Sleep(30);}
 info[4]=read(181)==1&&read(182)==17&&read(183)==1;if(!info[4])goto done;
 tap(552,448);tap(180,109);info[5]=until(17,18,3000);Sleep(500);
 tap(650,248);tap(650,248);info[6]=read(187)==19&&read(182)==17;Sleep(1500);
 tap(400,392);tap(180,109);info[7]=until(17,18,2000)&&read(187)==17;
 tap(650,248);tap(400,248);info[8]=until(182,18,3000)&&until(184,10,1000);Sleep(1500);
 tap(180,324);info[9]=until(183,0,3000)&&until(184,10,1000);Sleep(1000);
 tap(180,324);info[10]=until(183,1,3000)&&until(184,10,1000);
 info[11]=control("SSILENCE",1);tap(650,248);tap(400,248);info[12]=until(184,7,4000);info[13]=read(186)==1460;Sleep(500);
 info[14]=control("SSILENCE",0);tap(590,324);info[15]=until(181,1,3500)&&read(182)==19&&read(183)==1;info[16]=read(184)==7;Sleep(1500);
 info[17]=control("RSOURCE",0xa5)&&until(181,0,3000);tap(180,324);Sleep(300);info[18]=read(181)==0;info[19]=read(10)==2;
done:
 if(app){SendMessageW(app,0x10,0,0);info[20]=WaitForSingleObject((H)pi[0],7000)==0&&GetExitCodeProcess((H)pi[0],&code)&&code==0;}
 if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);finish();}
