/* Diagnostic only. Copies USB candidate assets into fresh emulator RAM. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
#define BAD ((H)0xffffffffu)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);extern int CloseHandle(H);extern H FindWindowW(const W*,const W*);extern H GetForegroundWindow(void);
extern H FindFirstFileW(const W*,void*);extern int FindNextFileW(H,void*);extern int FindClose(H);extern U32 GetFileAttributesW(const W*);
extern int GetSystemMemoryDivision(U32*,U32*,U32*);
extern U32 SetSystemMemoryDivision(U32);
extern U32 GetLastError(void);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern void Sleep(U32);extern void OutputDebugStringW(const W*);extern void ExitThread(U32);
static volatile U32 diagnostic_magic=0x4845524fu;static unsigned char data[16384];
static void number(U32 n){W t[11];for(int i=7;i>=0;i--)t[7-i]=L("0123456789ABCDEF")[(n>>(i*4))&15];t[8]=13;t[9]=10;t[10]=0;OutputDebugStringW(t);}
static int copyfile(const W*source,const W*target){H in=CreateFileW(source,0x80000000u,3,0,3,0x80,0),out=BAD;U32 n,w;int ok=0;
 OutputDebugStringW(source);number((U32)in);if(in==BAD){number(GetLastError());return 0;}out=CreateFileW(target,0x40000000u,1,0,source[5]=='B'?2:1,0x80,0);number((U32)out);if(out==BAD){number(GetLastError());goto done;}
 for(;;){n=0;w=0;if(!ReadFile(in,data,sizeof data,&n,0)||n>sizeof data){OutputDebugStringW(L("COPY READ FAIL"));number(GetLastError());goto done;}if(!n)break;if(!WriteFile(out,data,n,&w,0)||w!=n){OutputDebugStringW(L("COPY WRITE FAIL"));number(GetLastError());goto done;}}
 ok=FlushFileBuffers(out);OutputDebugStringW(L("COPY FLUSH"));number(ok);number(GetLastError());
done:if(out!=BAD)CloseHandle(out);CloseHandle(in);return ok;}
static void exportlogs(void){unsigned char entry[600] __attribute__((aligned(8)));H find=FindFirstFileW(L("\\DiskB\\Azera-splash-*.txt"),entry);if(find==BAD)return;
 do{W source[300],target[300];const W*name=(const W*)(entry+40);int i=0,j=0;const W*a=L("\\DiskB\\");while(a[i]){source[i]=a[i];i++;}while(name[j])source[i++]=name[j++];source[i]=0;i=j=0;a=L("\\DiskA\\__homebrew_test\\heron-native-");while(a[i]){target[i]=a[i];i++;}while(name[j])target[i++]=name[j++];target[i]=0;copyfile(source,target);
 }while(FindNextFileW(find,entry));FindClose(find);}
void CollectorEntry(void){if(diagnostic_magic!=0x4845524fu){ExitThread(9);return;}if(GetFileAttributesW(L("\\DiskA\\__homebrew_test\\emulator-only.txt"))==0xffffffffu){ExitThread(1);return;}
 U32 store=0,ram=0,page=0;if(GetSystemMemoryDivision(&store,&ram,&page)&&page){OutputDebugStringW(L("RAM STORE BEFORE"));number(store);number(ram);number(page);number(SetSystemMemoryDivision(store+1024));}
 for(int i=0;i<200&&GetFileAttributesW(L("\\DiskB\\AzeraSafeMenu-v1\\AzeraScene.dll"))==0xffffffffu;i++)Sleep(100);
 if(!copyfile(L("\\DiskA\\__homebrew_test\\AzeraHeronSplash.exe"),L("\\DiskB\\AzeraSafeMenu-v1\\AzeraHeronSplash.exe"))||!copyfile(L("\\DiskA\\__homebrew_test\\HeronSplash.bmp"),L("\\DiskB\\AzeraSafeMenu-v1\\HeronSplash.bmp"))){OutputDebugStringW(L("HERON NATIVE RAM STAGING FAILED\r\n"));ExitThread(2);return;}
 OutputDebugStringW(L("HERON NATIVE RAM STAGING SUCCESS\r\n"));
 U32 pi[4]={0};
 if(CreateProcessW(L("\\DiskA\\application\\Navi\\HMA2Navi.exe"),0,0,0,0,0,0,0,0,pi)){CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);}
 if(CreateProcessW(L("\\DiskA\\application\\UComH_New.exe"),0,0,0,0,0,0,0,0,pi)){CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);}
 if(CreateProcessW(L("\\DiskA\\application\\AV\\HGAMedia.exe"),0,0,0,0,0,0,0,0,pi)){CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);}
 Sleep(40000);exportlogs();
 {unsigned char entry[600];H existing=FindFirstFileW(L("\\DiskB\\Azera-splash-runtime-*.txt"),entry);if(existing==BAD){H target=FindWindowW(L("DMCONTAINER"),L("CAU_000"));if(target&&GetForegroundWindow()==target){OutputDebugStringW(L("HERON DIAGNOSTIC MANUAL LAUNCH: no automatic runtime log, exact CAU foreground\r\n"));if(CreateProcessW(L("\\DiskB\\AzeraSafeMenu-v1\\AzeraHeronSplash.exe"),0,0,0,0,0,0,0,0,pi)){CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);}Sleep(10000);exportlogs();}}else FindClose(existing);}
OutputDebugStringW(L("HERON NATIVE LOG EXPORT DONE\r\n"));
 ExitThread(0);}
