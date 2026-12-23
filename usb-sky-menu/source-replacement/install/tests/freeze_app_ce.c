/* EMULATOR ONLY (run_isv_native.py --freeze): stands in for GMarket.exe. Beats
 * the UI heartbeat for 3 s, marks the start healthy, then hangs inside
 * freeze_here() so the launcher's freeze capture (boot.c boot_capture_ui) can be
 * checked: its logged lr / stack must point into this program. */
#include "../common.h"
extern IA_API H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern IA_API void*MapViewOfFile(H,U32,U32,U32,U32);
extern void ExitThread(U32);
volatile U32 freeze_app_tag=0x465a4150u;
__attribute__((noinline,used)) void freeze_here(volatile U32*spin){for(;;){Sleep(1000);(*spin)++;}}
static void freeze_main(void){H m=CreateFileMappingW((H)0xffffffffu,0,4,0,64,L"AzeraGMarket.Heartbeat.v1");U32*hb=m?MapViewOfFile(m,2,0,0,64):0;volatile U32 spin=0;U32 k;freeze_app_tag++;
 Sleep(500);for(k=0;k<30&&hb;k++){hb[0]=0x47484231u;hb[1]++;hb[2]=1;hb[5]=0x113;hb[6]=7;hb[7]=GetTickCount();hb[8]=0x53544b31u;hb[9]=(U32)&spin;hb[10]=0x113;hb[11]=0x1234;hb[12]=GetTickCount();hb[13]=1;Sleep(100);}
 DeleteFileW(L"\DiskA\__gmarket_isv\root\DiskA3\GMarket\boot.pending");
 freeze_here(&spin);}
static void freeze_entry(void) __attribute__((noreturn,used));
static void freeze_entry(void){freeze_main();ExitThread(0);for(;;);}
__attribute__((naked)) void CollectorEntry(void){__asm__ volatile("bic sp, sp, #15\n\tb freeze_entry");}
