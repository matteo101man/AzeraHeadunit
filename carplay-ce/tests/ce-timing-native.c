/* Execute the production clock on the original CE ROM, using explicit lab time. */
#include "timing.c"
#include "tests/timing-fixture.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int ReadFile(H,void*,U32,U32*,void*);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern void ExitThread(U32);
static U32 info[32]={0x4d545a41,1};
static int save(const W*path,const void*p,U32 size){H f;U32 n=0;int ok;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,size,&n,0)&&n==size&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
void CollectorEntry(void){H input=0,output=0;U32 n=0,w=0;static const W done[]=L"\xfeffnative timing clock complete";
 input=CreateFileW(L("\\DiskB\\timing-commands.bin"),0x80000000u,1,0,3,0,0);if(input==(H)0xffffffffu){input=0;goto finish;}
 output=CreateFileW(L("\\DiskB\\timing-actual.bin"),0x40000000u,0,0,2,0x80,0);if(output==(H)0xffffffffu){output=0;goto finish;}info[2]=1;
 for(;;){if(!ReadFile(input,timing_command,64,&n,0))goto finish;if(!n){info[4]=1;break;}if(n!=64)goto finish;timing_fixture(timing_command,timing_result);if(!WriteFile(output,timing_result,128,&w,0)||w!=128)goto finish;info[3]++;}
 info[5]=FlushFileBuffers(output)!=0;info[6]=get32(timing_result+116)==1;info[7]=sizeof clock;
finish:
 info[8]=!input||CloseHandle(input);info[9]=!output||CloseHandle(output);cp_timing_stop(&clock);info[10]=!clock.active&&!clock.epoch&&!clock.ntp;
 save(L("\\DiskB\\timing-info.bin"),info,sizeof info);save(L("\\DiskB\\timing-result.txt"),done,sizeof done);ExitThread(0);
}
