typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H GetModuleHandleW(const W*);extern void*GetProcAddressW(H,const W*);extern U32 GetTickCount(void);extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern U32 GetLastError(void);extern U32 GetFileAttributesW(const W*);
#include "../runtime-log.c"
__attribute__((used)) void test_start(void){startlog();}
__attribute__((used)) void test_log(const W*s){logline(s);}
__attribute__((used)) void test_detach(void){runtime_log_detach();}
