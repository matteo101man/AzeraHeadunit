/* Does this CE image run VFP and NEON instructions in user mode?
 * Each step appends a line to \DiskA3\neon-probe.txt before running the next,
 * so an undefined-instruction fault shows exactly how far it got.
 * Build: python ce_build.py --out neon_probe.exe --cpu cortex-a8 --neon neon_probe.c */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int CloseHandle(H);
extern U32 SetFilePointer(H,int,int*,U32);
extern U32 GetTickCount(void);
extern void ExitThread(U32);
static const W path[]={'\\','D','i','s','k','A','3','\\','n','e','o','n','-','p','r','o','b','e','.','t','x','t',0};
static void put(const char*s){H f=CreateFileW(path,0x40000000u,0,0,4/*OPEN_ALWAYS*/,0x80,0);U32 n=0,len=0;
 if(f==(H)0xffffffffu)return;SetFilePointer(f,0,0,2);while(s[len])len++;WriteFile(f,s,len,&n,0);WriteFile(f,"\r\n",2,&n,0);CloseHandle(f);}
static char*num(char*o,U32 v){char t[12];int n=0;do{t[n++]=(char)('0'+v%10);v/=10;}while(v);while(n)*o++=t[--n];*o=0;return o;}
static void put2(const char*a,U32 v,const char*b){char line[96];char*o=line;while(*a)*o++=*a++;o=num(o,v);while(*b)*o++=*b++;*o=0;put(line);}
static volatile double vd_a=1.5,vd_b=2.25;static volatile U32 sink;
__attribute__((noinline)) static U32 vfp_step(void){double r=vd_a+vd_b;return (U32)(r*4.0);} /* 15 */
__attribute__((noinline)) static U32 neon_int_step(void){U32 out;
 __asm__ volatile("vmov.i32 q0,#3\n vadd.i32 q0,q0,q0\n vmov.32 %0,d0[0]":"=r"(out)::"q0");return out;} /* 6 */
__attribute__((noinline)) static U32 neon_float_step(void){U32 out;
 __asm__ volatile("vmov.f32 q1,#2.0\n vmul.f32 q1,q1,q1\n vcvt.u32.f32 q1,q1\n vmov.32 %0,d2[0]":"=r"(out)::"q1");return out;} /* 4 */
__attribute__((noinline)) static U32 neon_loop(U32 n){U32 out;
 __asm__ volatile("vmov.i32 q0,#1\n vmov.i32 q1,#0\n1: vadd.i32 q1,q1,q0\n vadd.i32 q1,q1,q0\n vadd.i32 q1,q1,q0\n vadd.i32 q1,q1,q0\n subs %1,%1,#1\n bne 1b\n vmov.32 %0,d2[0]"
  :"=r"(out),"+r"(n)::"q0","q1","cc");return out;}
__attribute__((noinline)) static U32 arm_loop(U32 n){U32 a=0,b=0,c=0,d=0;
 while(n--){__asm__ volatile("add %0,%0,#1\n add %1,%1,#1\n add %2,%2,#1\n add %3,%3,#1":"+r"(a),"+r"(b),"+r"(c),"+r"(d));}return a+b+c+d;}
void CollectorEntry(void){U32 t,v;
 put("neon-probe v1: start");
 v=vfp_step();put2("vfp double add ok, result=",v," (expect 15)");
 v=neon_int_step();put2("neon integer ok, result=",v," (expect 6)");
 v=neon_float_step();put2("neon float ok, result=",v," (expect 4)");
 t=GetTickCount();v=neon_loop(5000000);put2("neon loop 20M lane-ops x4 ms=",GetTickCount()-t,"");
 t=GetTickCount();v=arm_loop(5000000);put2("arm loop 20M scalar adds ms=",GetTickCount()-t,"");
 put("neon-probe v1: done");ExitThread(0);}
