
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern void OutputDebugStringW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int CloseHandle(H);
extern void ExitThread(U32);
extern H FindWindowW(const W*,const W*);
extern int PostMessageW(H,U32,U32,U32);
static unsigned char buffer[4096] __attribute__((aligned(8)));
static int verify(const W*path,U32 size,U32 expected){H h;U32 total=0,crc=0xffffffffu,n,i,j;int ok=1;
 h=CreateFileW(path,0x80000000u,1,0,3,0,0);if(h==(H)-1)return 0;
 while(1){if(!ReadFile(h,buffer,sizeof buffer,&n,0)){ok=0;break;}if(!n)break;total+=n;if(total>size){ok=0;break;}for(i=0;i<n;i++){crc^=buffer[i];for(j=0;j<8;j++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);}}
 if(!CloseHandle(h))ok=0;return ok&&total==size&&~crc==expected;
}
void CollectorEntry(void){U32 pi[4]={0},si[17]={68},start;H w=0,dialog;int sent=0,confirmed=0,ok=1;
 if(GetFileAttributesW(L("\\DiskB\\emulator-only.txt"))==0xffffffffu||GetFileAttributesW(L("\\DiskA3"))!=0xffffffffu){OutputDebugStringW(L("GM TEST REFUSED: volume guard"));ExitThread(1);return;}
 if(!CreateDirectoryW(L("\\DiskA3"),0)){ExitThread(2);return;}
 if(!CreateProcessW(L("\\DiskB\\GMarketManage.exe"),0,0,0,0,0,0,0,si,pi)){OutputDebugStringW(L("GM TEST MANAGER LAUNCH FAILED"));ExitThread(3);return;}
 if(pi[1])CloseHandle((H)pi[1]);OutputDebugStringW(L("GM TEST MANAGER LAUNCHED"));start=GetTickCount();
 while(GetTickCount()-start<90000u){
  if(!sent){w=FindWindowW(L("GMarketRecovery"),0);if(w){PostMessageW(w,0x111,101,0);sent=1;OutputDebugStringW(L("GM TEST REPAIR BUTTON"));}}
  if(sent&&!confirmed){dialog=FindWindowW(L("#32770"),L("Azera Hyundai Menu App"));if(dialog){PostMessageW(dialog,0x111,6,0);confirmed=1;OutputDebugStringW(L("GM TEST CONFIRMED"));}}
  if(GetFileAttributesW(L("\\DiskA3\\Isv\\MatMessage.dll"))!=0xffffffffu)break;Sleep(100);
 }
 if(!verify(L("\\DiskA3\\GMarket-v2\\AzeraHeronSplash.exe"),13824u,0x107e7407u))ok=0;
if(!verify(L("\\DiskA3\\GMarket-v2\\AzeraScene.dll"),315392u,0x5975577du))ok=0;
if(!verify(L("\\DiskA3\\GMarket-v2\\AzeraVoice.exe"),23040u,0xf666f1deu))ok=0;
if(!verify(L("\\DiskA3\\GMarket-v2\\AzeraWifiCheck.exe"),16384u,0x910620bfu))ok=0;
if(!verify(L("\\DiskA3\\GMarketRecovery\\GMarketManage.exe"),2485760u,0xc47c7c2eu))ok=0;
if(!verify(L("\\DiskA3\\GMarket-v2\\HeronSplash.bmp"),2012310u,0xe39e73c4u))ok=0;
if(!verify(L("\\DiskA3\\Isv\\MatMessage.dll"),10752u,0xb810f110u))ok=0;
 if(ok)OutputDebugStringW(L("GM TEST PASS: RECOVERY AND ALL INTERNAL PAYLOADS VERIFIED"));else OutputDebugStringW(L("GM TEST FAIL: INTERNAL PAYLOAD VERIFICATION"));
 CloseHandle((H)pi[0]);ExitThread(ok?0:4);
}
