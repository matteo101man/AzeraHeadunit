/* Private original-ROM execution. Identity/credential fixtures are not real. */
#include "csm-fixture.c"
typedef uint32_t U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);extern int CloseHandle(H);extern void ExitThread(U32);
static U32 info[16]={0x4d535a41,1};
static U32 save(const W*path,const void*data,U32 n){U32 written=0,ok;H f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,data,n,&written,0)&&written==n&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
void CollectorEntry(void){static const W done[]=L"\xfeffnative CSM probe complete - Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)";
 info[2]=ControlTests();info[3]=StreamTests();info[4]=id_bytes;info[5]=certificate_bytes;info[6]=signature_bytes;info[7]=Size();
 info[8]=save(L("\\DiskB\\csm-identity.bin"),id_frame,id_bytes);info[9]=save(L("\\DiskB\\csm-certificate-fixture.bin"),certificate_frame,certificate_bytes);info[10]=save(L("\\DiskB\\csm-signature-fixture.bin"),signature_frame,signature_bytes);
 if(save(L("\\DiskB\\csm-info.bin"),info,sizeof info))save(L("\\DiskB\\csm-result.txt"),done,sizeof done);ExitThread(0);
}
