/* Read-only capability probe in a disposable original-ROM emulator boot. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct {U32 size;W type[17],name[129];} RAS_DEVICE;
extern U32 RasEnumDevicesW(RAS_DEVICE*,U32*,U32*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int MoveFileW(const W*,const W*);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
static volatile U32 version=1;
static RAS_DEVICE devices[16];
static U32 header[8]={0x50525a41,1,0,0,0,0,0,0};
static int write(H file,const void*data,U32 n){U32 off=0,written,part;while(off<n){part=n-off;if(part>256)part=256;
 if(!WriteFile(file,(const unsigned char*)data+off,part,&written,0)||written!=part)return 0;off+=part;}return 1;}
void CollectorEntry(void){U32 bytes=0,count=0,r;H file;int ok;
 if(version!=1){ExitThread(9);return;}
 header[2]=sizeof(RAS_DEVICE);header[3]=RasEnumDevicesW(0,&bytes,&count);header[4]=bytes;header[5]=count;
 devices[0].size=sizeof(RAS_DEVICE);bytes=sizeof(devices);count=0;r=RasEnumDevicesW(devices,&bytes,&count);
 header[6]=r;header[7]=count;if(count>16)count=0;
 file=CreateFileW(L("\\DiskB\\ras-probe.tmp"),0x40000000u,0,0,2,0x80,0);
 if(file==(H)0xffffffffu){ExitThread(9);return;}
 ok=write(file,header,sizeof(header))&&write(file,devices,count*sizeof(RAS_DEVICE))&&FlushFileBuffers(file);
 if(!CloseHandle(file))ok=0;
 if(!ok||!MoveFileW(L("\\DiskB\\ras-probe.tmp"),L("\\DiskB\\ras-probe.bin"))){ExitThread(9);return;}
 file=CreateFileW(L("\\DiskB\\completion.tmp"),0x40000000u,0,0,2,0x80,0);
 if(file==(H)0xffffffffu){ExitThread(9);return;}
 {const W text[]={0xfeff,'P','A','S','S',' ','r','a','s',' ','p','r','o','b','e',' ','c','o','m','p','l','e','t','e'};
  ok=write(file,text,sizeof(text))&&FlushFileBuffers(file);}
 if(!CloseHandle(file))ok=0;
 if(!ok||!MoveFileW(L("\\DiskB\\completion.tmp"),L("\\DiskB\\result.txt"))){ExitThread(9);return;}
 OutputDebugStringW(L("AZERA RAS READONLY PROBE COMPLETE"));ExitThread(0);
}
