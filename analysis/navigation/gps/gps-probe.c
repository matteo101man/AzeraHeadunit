/* GPS feed probe (read-only, car-side). NOT part of any package yet.
 *
 * Copies DrFish.exe's outgoing HBM datagram (512 bytes at fixed VA 0x000A4BF0,
 * DrFish has relocations stripped, ImageBase 0x10000) with ReadProcessMemory and
 * appends it to \DiskA3\GPSProbe\hbm.bin. No sockets, no GPS1:/COM2: opens, no
 * writes into any OEM process. Decode on the PC with decode_hbm.py.
 *
 * Record format (little endian): u32 magic 'HBMR', u32 GetTickCount, u32 flags,
 * then 512 raw bytes. flags bit0 = HMA2Navi.exe present, bit1 = anchors verified.
 * A 64-byte text header line per run records process presence and anchor result.
 *
 * Runs PROBE_SECONDS then exits. Safe to kill at any time.
 */
typedef unsigned long U32;typedef unsigned short W;typedef void *H;
extern H LoadLibraryW(const W *);
extern H GetProcAddressW(H,const W *);
extern U32 GetLastError(void);
extern void Sleep(U32);
extern U32 GetTickCount(void);
extern H CreateFileW(const W *,U32,U32,void *,U32,U32,H);
extern int WriteFile(H,const void *,U32,U32 *,void *);
extern U32 SetFilePointer(H,long,long *,U32);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W *,void *);
extern H OpenProcess(U32,int,U32);
extern int ReadProcessMemory(H,const void *,void *,U32,U32 *);
#define L(s) ((const W*)L##s)

#define PROBE_SECONDS 600
#define HBM_VA        0x000A4BF0UL   /* DAT_000a4bf0: u32 type=1001, u32 seq, payload */
#define HBM_SIZE      0x200

typedef struct {U32 size,usage,pid,heap,module,threads,parent;long pri;U32 flags;
 W exe[260];U32 membase,accesskey;} PE32W;
typedef H (*SNAP)(U32,U32);typedef int (*P32)(H,PE32W *);typedef int (*CLOSESNAP)(H);

static int wieq(const W *a,const char *b){
 for(;*a&&*b;a++,b++){W x=*a,y=(W)(unsigned char)*b;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}
 return *a==0&&*b==0;}

/* Returns pid of DrFish.exe (0 if absent); *navi set if HMA2Navi.exe exists. */
static U32 find_processes(int *navi){
 H th=LoadLibraryW(L("toolhelp.dll"));SNAP snap;P32 first,next;CLOSESNAP closesnap;H s;PE32W e;U32 pid=0;
 *navi=0;if(!th)return 0;
 snap=(SNAP)GetProcAddressW(th,L("CreateToolhelp32Snapshot"));
 first=(P32)GetProcAddressW(th,L("Process32First"));
 next=(P32)GetProcAddressW(th,L("Process32Next"));
 closesnap=(CLOSESNAP)GetProcAddressW(th,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!next)return 0;
 s=snap(2/*TH32CS_SNAPPROCESS*/,0);if(!s||s==(H)-1)return 0;
 e.size=sizeof e;
 if(first(s,&e))do{
  if(wieq(e.exe,"drfish.exe"))pid=e.pid;
  if(wieq(e.exe,"hma2navi.exe"))*navi=1;
  e.size=sizeof e;
 }while(next(s,&e));
 if(closesnap)closesnap(s);else CloseHandle(s);
 return pid;}

static int rd(H p,U32 va,void *out,U32 n){U32 got=0;return ReadProcessMemory(p,(const void*)va,out,n,&got)&&got==n;}

/* Code anchors from the analysed DrFish.exe (sha256 6f25ab8e...4fe1e):
 * 0x15270 mov r3,#0x7100 / 0x15278 orr r0,r3,#0x48  -> htons(29000)
 * 0x1574C mov r2,#0x300  / 0x15750 orr r3,r2,#0xe9  -> data_type 1001
 * 0x15760 mov r2,#0x200                              -> send length */
static int anchors(H p){U32 w;
 return rd(p,0x15270,&w,4)&&w==0xE3A03C71&&rd(p,0x15278,&w,4)&&w==0xE3830048&&
        rd(p,0x1574C,&w,4)&&w==0xE3A02C03&&rd(p,0x15750,&w,4)&&w==0xE38230E9&&
        rd(p,0x15760,&w,4)&&w==0xE3A02C02;}

static void put(H f,const void *d,U32 n){U32 w;WriteFile(f,d,n,&w,0);}
static void hex8(char *o,U32 v){int i;for(i=7;i>=0;i--){o[i]="0123456789ABCDEF"[v&15];v>>=4;}}

int WinMain(H a,H b,W *c,int d){
 static unsigned char cur[HBM_SIZE],chk[HBM_SIZE];
 U32 pid,start,lastseq=0xFFFFFFFF,rec[3];int navi=0,ok=0,i,same;H proc=0,f;char hdr[64];
 CreateDirectoryW(L("\\DiskA3\\GPSProbe"),0);
 f=CreateFileW(L("\\DiskA3\\GPSProbe\\hbm.bin"),0x40000000,0,0,4/*OPEN_ALWAYS*/,0x80,0);
 if(f==(H)-1)return 1;
 SetFilePointer(f,0,0,2/*FILE_END*/);
 start=GetTickCount();
 while(GetTickCount()-start<PROBE_SECONDS*1000UL){
  if(!proc){pid=find_processes(&navi);
   if(pid)proc=OpenProcess(0x10/*PROCESS_VM_READ*/,0,pid);
   if(proc)ok=anchors(proc);
   for(i=0;i<64;i++)hdr[i]=' ';
   hdr[0]='#';hdr[1]='R';hdr[2]='U';hdr[3]='N';hex8(hdr+5,GetTickCount());
   hdr[14]='P';hex8(hdr+16,pid);hdr[25]='N';hdr[27]=(char)('0'+navi);
   hdr[29]='A';hdr[31]=(char)('0'+ok);hdr[33]='E';hex8(hdr+35,proc?0:GetLastError());hdr[63]='\n';
   put(f,hdr,64);FlushFileBuffers(f);
   if(!proc||!ok){if(proc){CloseHandle(proc);proc=0;}Sleep(5000);continue;}
  }
  /* Two consecutive reads must match byte-for-byte: rejects torn copies. */
  if(!rd(proc,HBM_VA,cur,HBM_SIZE)||!rd(proc,HBM_VA,chk,HBM_SIZE)){CloseHandle(proc);proc=0;continue;}
  same=1;for(i=0;i<HBM_SIZE;i++)if(cur[i]!=chk[i]){same=0;break;}
  if(same&&*(U32*)cur==1001&&*(U32*)(cur+4)!=lastseq){
   lastseq=*(U32*)(cur+4);
   rec[0]=0x524D4248;rec[1]=GetTickCount();rec[2]=(U32)navi|((U32)ok<<1);
   put(f,rec,12);put(f,cur,HBM_SIZE);
   if((lastseq&15)==0)FlushFileBuffers(f);
  }
  Sleep(50);
 }
 FlushFileBuffers(f);CloseHandle(f);if(proc)CloseHandle(proc);
 return 0;}
