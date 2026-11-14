/* Emulator-only RAM staging for the original OEM optional DLL loader.
 * Never shipped on USB. Requires the emulator marker and refuses existing DiskA3.
 * No OEM file, ROM, physical volume, registry or driver commands are changed. */
typedef unsigned int U32; typedef unsigned short W; typedef void* H;
#define L(s) ((const W*)L##s)
#define BAD ((H)0xffffffffu)
extern U32 GetFileAttributesW(const W*);
extern int CreateDirectoryW(const W*,void*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int MoveFileW(const W*,const W*);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
static unsigned char buffer[16384];
static H src=BAD,dst=BAD;
#include "expected.h"
static U32 crc(U32 value,const unsigned char*p,U32 n){while(n--){value^=*p++;for(U32 j=0;j<8;j++)value=(value>>1)^((0u-(value&1))&0xedb88320u);}return value;}
void CollectorEntry(void){U32 total=0,value=0xffffffffu,n=0,w=0;int ok=0;
 if(GetFileAttributesW(L("\\DiskA\\__homebrew_test\\emulator-only.txt"))==0xffffffffu){OutputDebugStringW(L("RAM staging refused: emulator marker absent\r\n"));goto finish;}
 if(GetFileAttributesW(L("\\DiskA3"))!=0xffffffffu){OutputDebugStringW(L("RAM staging refused: DiskA3 already exists\r\n"));goto finish;}
 src=CreateFileW(L("\\DiskA\\__homebrew_test\\MatMessage.dll"),0x80000000u,1,0,3,0x80,0);if(src==BAD)goto finish;
 if(!CreateDirectoryW(L("\\DiskA3"),0)||!CreateDirectoryW(L("\\DiskA3\\Isv"),0))goto finish;
 dst=CreateFileW(L("\\DiskA3\\Isv\\MatMessage.partial"),0x40000000u,1,0,1,0x80,0);if(dst==BAD)goto finish;
 for(;;){if(!ReadFile(src,buffer,sizeof buffer,&n,0)||n>sizeof buffer)goto finish;if(!n)break;
  if(n>EXPECTED_BYTES-total||!WriteFile(dst,buffer,n,&w,0)||w!=n)goto finish;
  total+=n;value=crc(value,buffer,n);}
 if(total!=EXPECTED_BYTES||(value^0xffffffffu)!=EXPECTED_CRC||!FlushFileBuffers(dst))goto finish;
 CloseHandle(dst);dst=BAD;
 ok=MoveFileW(L("\\DiskA3\\Isv\\MatMessage.partial"),L("\\DiskA3\\Isv\\MatMessage.dll"));
finish:
 if(src!=BAD)CloseHandle(src);if(dst!=BAD)CloseHandle(dst);
#ifdef EXPECTED_SCENE_BYTES
 if(ok){
  /* Disposable emulator RAM only, gated above by the host-created marker. */
  src=BAD;dst=BAD;total=0;value=0xffffffffu;ok=0;
  if(GetFileAttributesW(L("\\DiskB"))==0xffffffffu)CreateDirectoryW(L("\\DiskB"),0);
  if(CreateDirectoryW(L("\\DiskB\\AzeraSafeMenu-v1"),0)){
   src=CreateFileW(L("\\DiskA\\__homebrew_test\\AzeraScene.dll"),0x80000000u,1,0,3,0x80,0);
   if(src!=BAD)dst=CreateFileW(L("\\DiskB\\AzeraSafeMenu-v1\\AzeraScene.dll"),0x40000000u,1,0,1,0x80,0);
   if(dst!=BAD){for(;;){if(!ReadFile(src,buffer,sizeof buffer,&n,0)||n>sizeof buffer)break;if(!n){ok=1;break;}
    if(n>EXPECTED_SCENE_BYTES-total||!WriteFile(dst,buffer,n,&w,0)||w!=n)break;total+=n;value=crc(value,buffer,n);}
    ok=ok&&total==EXPECTED_SCENE_BYTES&&(value^0xffffffffu)==EXPECTED_SCENE_CRC&&FlushFileBuffers(dst);
   }
  }
  if(src!=BAD)CloseHandle(src);if(dst!=BAD)CloseHandle(dst);
 }
#endif
#ifdef EXPECTED_CE_BYTES
 if(ok){
  src=CreateFileW(L("\\DiskA\\__homebrew_test\\AzeraDesktop.exe"),0x80000000u,1,0,3,0x80,0);dst=BAD;total=0;value=0xffffffffu;ok=0;
  if(src!=BAD&&CreateDirectoryW(L("\\DiskA3\\CeAccess"),0)){
   dst=CreateFileW(L("\\DiskA3\\CeAccess\\AzeraDesktop.partial"),0x40000000u,1,0,1,0x80,0);
   if(dst!=BAD){for(;;){if(!ReadFile(src,buffer,sizeof buffer,&n,0)||n>sizeof buffer)break;if(!n){ok=1;break;}
    if(n>EXPECTED_CE_BYTES-total||!WriteFile(dst,buffer,n,&w,0)||w!=n)break;total+=n;value=crc(value,buffer,n);}
    ok=ok&&total==EXPECTED_CE_BYTES&&(value^0xffffffffu)==EXPECTED_CE_CRC&&FlushFileBuffers(dst);
    CloseHandle(dst);dst=BAD;if(ok)ok=MoveFileW(L("\\DiskA3\\CeAccess\\AzeraDesktop.partial"),L("\\DiskA3\\CeAccess\\AzeraDesktop.exe"));
   }
  }
  if(src!=BAD)CloseHandle(src);if(dst!=BAD)CloseHandle(dst);
 }
#endif
 OutputDebugStringW(ok?L("AZERA EMULATOR RAM PLUGIN STAGING SUCCESS\r\n"):L("AZERA EMULATOR RAM PLUGIN STAGING REFUSED OR FAILED\r\n"));ExitThread(ok?0:1);
}
