/* Targeted ARM Windows CE collector. Only the exact primary map is copied.
 * Internal files are opened GENERIC_READ/OPEN_EXISTING. All mutations are DiskB.
 * No registry access, device IOCTL, raw storage, installation or OEM updates.
 */
typedef unsigned int U32;
typedef unsigned short W;
typedef unsigned long long U64;
typedef void *H;
#define BAD ((H)0xffffffffu)
#define LIT(s) ((const W*)L##s)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int CloseHandle(H);
extern int FlushFileBuffers(H);
extern U32 GetFileSize(H,U32*);
extern int MoveFileW(const W*,const W*);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern void SetLastError(U32);
extern U32 GetModuleFileNameW(H,W*,U32);
extern H GetModuleHandleW(const W*);
extern void *GetProcAddressW(H,const W*);
extern int MessageBoxW(H,const W*,const W*,U32);
extern void ExitThread(U32);
typedef struct {U32 attr,time[6],high,low,oid;W name[260];} FIND;
extern H FindFirstFileW(const W*,FIND*);
extern int FindNextFileW(H,FIND*);
extern int FindClose(H);
typedef struct {U32 style;void *proc;int cls,win;H instance,icon,cursor,brush;const W *menu,*name;} WC;
typedef struct {H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
extern U32 RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int ShowWindow(H,int);
extern int DestroyWindow(H);
extern int SetWindowTextW(H,const W*);
extern int PeekMessageW(MSG*,H,U32,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);

static const W *source=LIT("\\DiskA2\\MAP\\MAPDATA\\NA_LE.haftlt");
static const W *outputroot=LIT("\\DiskB\\Azera-navigation-map-backup");
static W run[260];
static H logh=BAD,win=0,statuswin=0;
static U32 stopped,logbad,err;
static unsigned char buffer[65536] __attribute__((aligned(32)));
static U32 crc_table[256];
void *memset(void*p,int c,U32 n){unsigned char*q=p;while(n--)*q++=(unsigned char)c;return p;}
void *memcpy(void*p,const void*s,U32 n){unsigned char*q=p;const unsigned char*r=s;while(n--)*q++=*r++;return p;}
static U32 len(const W*s){U32 n=0;while(s[n])n++;return n;}
static int prefix(const W*s,const W*p){while(*p)if(*s++!=*p++)return 0;return 1;}
static int join(W*out,const W*a,const W*b){U32 i,n=len(a),m=len(b);if(n+m+2>=260)return 0;for(i=0;i<n;i++)out[i]=a[i];out[n++]=92;for(i=0;i<=m;i++)out[n+i]=b[i];return 1;}
static void hex(W*out,U32 v){const W*d=LIT("0123456789ABCDEF");U32 i;for(i=0;i<8;i++)out[i]=d[(v>>(28-i*4))&15];out[8]=0;}
static int outpath(const W*p){return prefix(p,outputroot)&&prefix(p,run)&&p[len(run)]==92;}
static H createout(const W*p){if(!outpath(p)){SetLastError(5);return BAD;}return CreateFileW(p,0x40000000u,1,0,1,0x80,0);}
static void logw(const W*s){U32 n=len(s)*2,w=0;if(logh!=BAD&&(!WriteFile(logh,s,n,&w,0)||w!=n))logbad=1;}
static void logn(U32 n){W h[9];hex(h,n);logw(LIT("0x"));logw(h);}
static void line(const W*s){logw(s);logw(LIT("\r\n"));if(logh!=BAD&&!FlushFileBuffers(logh))logbad=1;}
static const W *why(U32 code){switch(code){case 2:return LIT("File not found");case 3:return LIT("Folder not found");case 5:return LIT("Access denied");case 32:return LIT("File in use");case 39:case 112:return LIT("USB is full");case 21:case 1167:return LIT("Drive unavailable");case 23:return LIT("Copy verification failed");case 1223:return LIT("Cancelled");default:return LIT("Read/write error; see report");}}
static void error(const W*step,U32 code){err=code;logw(step);logw(LIT(" error="));logn(code);logw(LIT(" "));line(why(code));}
static int proc(H h,U32 m,U32 w,U32 l){if(m==0x10||(m==0x111&&(w&65535)==1)){stopped=1;return 0;}return DefWindowProcW(h,m,w,l);}
static void pump(const W*s){MSG m;if(statuswin)SetWindowTextW(statuswin,s);while(PeekMessageW(&m,0,0,0,1)){if(m.msg==0x12)stopped=1;TranslateMessage(&m);DispatchMessageW(&m);}}
static void progress(const W*stage,U64 done,U32 total){W s[240],n[9];U32 i=0,j=0;while(stage[j])s[i++]=stage[j++];s[i++]=13;s[i++]=10;hex(n,(U32)done);for(j=0;j<8;j++)s[i++]=n[j];const W*t=LIT(" / ");for(j=0;t[j];j++)s[i++]=t[j];hex(n,total);for(j=0;j<8;j++)s[i++]=n[j];t=LIT(" bytes (hex)\r\nOutput: DiskB / Azera-navigation-map-backup\r\nKeep USB connected until finished.");for(j=0;t[j];j++)s[i++]=t[j];s[i]=0;pump(s);}
static void ui(void){WC c;memset(&c,0,sizeof c);c.proc=(void*)proc;c.instance=GetModuleHandleW(0);c.brush=(H)6;c.name=LIT("AzeraTargetedMapReader");if(!RegisterClassW(&c))return;win=CreateWindowExW(0,c.name,LIT("Azera Traffic Lookup Collector"),0x10c00000,30,35,730,350,0,0,c.instance,0);if(!win)return;statuswin=CreateWindowExW(0,LIT("STATIC"),LIT("Reading NA_LE.haftlt only..."),0x50000000,15,25,690,205,win,0,c.instance,0);CreateWindowExW(0,LIT("BUTTON"),LIT("Stop copy"),0x50000000,230,255,260,45,win,(H)1,c.instance,0);ShowWindow(win,5);pump(LIT("Checking the exact primary map file..."));}
static void crctable(void){U32 i,j,c;for(i=0;i<256;i++){c=i;for(j=0;j<8;j++)c=(c>>1)^((0u-(c&1))&0xedb88320u);crc_table[i]=c;}}
static U32 crcbytes(U32 crc,const unsigned char*p,U32 n){while(n--)crc=crc_table[(crc^*p++)&255]^(crc>>8);return crc;}
static void inventory(void){FIND f;H h;U32 n=0,code;line(LIT("MATCHING FILE METADATA (only the exact lookup file is copied):"));h=FindFirstFileW(LIT("\\DiskA2\\MAP\\MAPDATA\\NA_LE.haftlt*"),&f);if(h==BAD){logw(LIT("Enumeration error="));logn(GetLastError());line(LIT(""));return;}do{logw(f.name);logw(LIT(" size_high="));logn(f.high);logw(LIT(" size_low="));logn(f.low);logw(LIT(" attributes="));logn(f.attr);line(LIT(""));if(++n>=256||stopped||logbad)break;}while(FindNextFileW(h,&f));code=GetLastError();FindClose(h);if(code!=18&&code!=0){logw(LIT("Enumeration ended error="));logn(code);line(LIT(""));}}
static int collect(void){W part[260],dest[260];H src=BAD,dst=BAD,verify=BAD;U32 high=0,total,nr,nw,crc=0xffffffffu,check=0xffffffffu;U64 done=0,checked=0;int ok=0;
 join(part,run,LIT("NA_LE.haftlt.partial"));join(dest,run,LIT("NA_LE.haftlt"));
 src=CreateFileW(source,0x80000000u,1,0,3,0x80,0);if(src==BAD){error(LIT("OPEN PRIMARY MAP FAILED"),GetLastError());goto cleanup;}
 SetLastError(0);total=GetFileSize(src,&high);if(total==0xffffffffu&&GetLastError()!=0){error(LIT("GET SIZE FAILED"),GetLastError());goto cleanup;}
 logw(LIT("Source bytes high="));logn(high);logw(LIT(" low="));logn(total);line(LIT(""));
 if(high){error(LIT("Map exceeds single-file FAT32 limit; no copy started"),223);goto cleanup;}if(!total){error(LIT("Primary map is empty"),23);goto cleanup;}
 {int(*space)(const W*,U64*,U64*,U64*)=GetProcAddressW(GetModuleHandleW(LIT("coredll.dll")),LIT("GetDiskFreeSpaceExW"));U64 freeb,capacity,volume;
  if(space){if(!space(LIT("\\DiskB"),&freeb,&capacity,&volume)){error(LIT("USB FREE SPACE CHECK FAILED"),GetLastError());goto cleanup;}if(freeb<(U64)total+1048576u){error(LIT("USB needs map size plus 1 MB free"),112);goto cleanup;}}
  else line(LIT("Free-space API unavailable; write errors will stop copying."));}
 if(logbad||stopped)goto cleanup;
 dst=createout(part);if(dst==BAD){error(LIT("CREATE USB FILE FAILED"),GetLastError());goto cleanup;}
 crctable();
 while(!stopped&&!logbad){progress(LIT("Copying NA_LE.haftlt"),done,total);if(stopped)break;nr=0;if(!ReadFile(src,buffer,sizeof buffer,&nr,0)){error(LIT("SOURCE READ FAILED"),GetLastError());goto cleanup;}if(!nr)break;if(nr>sizeof buffer||done+nr>total){error(LIT("Source size changed during copy"),23);goto cleanup;}nw=0;if(!WriteFile(dst,buffer,nr,&nw,0)||nw!=nr){error(LIT("USB WRITE FAILED"),GetLastError()?GetLastError():29);goto cleanup;}crc=crcbytes(crc,buffer,nr);done+=nr;}
 if(stopped||logbad)goto cleanup;if(done!=total){error(LIT("Source ended early"),23);goto cleanup;}
 SetLastError(0);nr=GetFileSize(src,&high);if(nr!=total||high||(nr==0xffffffffu&&GetLastError()!=0)){error(LIT("Source size changed"),23);goto cleanup;}
 if(!FlushFileBuffers(dst)){error(LIT("USB FLUSH FAILED"),GetLastError());goto cleanup;}CloseHandle(dst);dst=BAD;CloseHandle(src);src=BAD;
 if(!outpath(part))goto cleanup;verify=CreateFileW(part,0x80000000u,1,0,3,0x80,0);if(verify==BAD){error(LIT("USB READBACK OPEN FAILED"),GetLastError());goto cleanup;}
 while(!stopped&&!logbad){progress(LIT("Verifying USB copy"),checked,total);if(stopped)break;nr=0;if(!ReadFile(verify,buffer,sizeof buffer,&nr,0)){error(LIT("USB READBACK FAILED"),GetLastError());goto cleanup;}if(!nr)break;if(nr>sizeof buffer||checked+nr>total){error(LIT("USB readback size mismatch"),23);goto cleanup;}check=crcbytes(check,buffer,nr);checked+=nr;}
 if(stopped||logbad)goto cleanup;CloseHandle(verify);verify=BAD;crc^=0xffffffffu;check^=0xffffffffu;logw(LIT("Source CRC32="));logn(crc);logw(LIT(" USB CRC32="));logn(check);line(LIT(""));
 if(checked!=done||check!=crc){error(LIT("COPY VERIFICATION FAILED"),23);goto cleanup;}if(logbad)goto cleanup;
 if(!outpath(part)||!outpath(dest))goto cleanup;if(!MoveFileW(part,dest)){error(LIT("USB FINAL NAME FAILED"),GetLastError());goto cleanup;}
 line(LIT("VERIFIED COPY COMPLETE: NA_LE.haftlt"));ok=!logbad;
cleanup:
 if(src!=BAD)CloseHandle(src);if(dst!=BAD)CloseHandle(dst);if(verify!=BAD)CloseHandle(verify);logw(LIT("Bytes copied high="));logn((U32)(done>>32));logw(LIT(" low="));logn((U32)done);line(LIT(""));if(stopped)error(LIT("STOPPED; keep .partial file and report"),1223);if(logbad)ok=0;return ok;
}
__attribute__((used)) void CollectorEntry(void){W exe[260],name[16],path[260];U32 i,wrote=0,created=0;int ok=0;unsigned char bom[2]={255,254};
 memset(exe,0,sizeof exe);if(!GetModuleFileNameW(0,exe,260)||!prefix(exe,LIT("\\DiskB\\"))){MessageBoxW(0,LIT("Run this program from the USB:\r\nDiskB / AzeraNavMapGrab / AzeraNavMapGrab.exe"),LIT("Azera Map Collector"),0);ExitThread(1);return;}
 if(GetFileAttributesW(LIT("\\DiskB"))==0xffffffffu||!(GetFileAttributesW(LIT("\\DiskB"))&16)){MessageBoxW(0,LIT("USB DiskB unavailable. No files copied."),LIT("Azera Map Collector"),0);ExitThread(1);return;}
 if(!CreateDirectoryW(outputroot,0)&&GetLastError()!=183){MessageBoxW(0,LIT("Cannot create Azera-navigation-map-backup on USB. Check free space."),LIT("Azera Map Collector"),0);ExitThread(1);return;}
 for(i=1;i<10000;i++){name[0]=82;name[1]=117;name[2]=110;hex(name+3,i);if(!join(run,outputroot,name))break;if(CreateDirectoryW(run,0)){created=1;break;}if(GetLastError()!=183)break;}
 if(!created){MessageBoxW(0,LIT("Cannot create a new backup folder on USB."),LIT("Azera Map Collector"),0);ExitThread(1);return;}
 join(path,run,LIT("report.txt"));logh=createout(path);if(logh==BAD){MessageBoxW(0,LIT("Cannot create report on USB. No map copy started."),LIT("Azera Map Collector"),0);ExitThread(1);return;}
 if(!WriteFile(logh,bom,2,&wrote,0)||wrote!=2)logbad=1;
 line(LIT("AZERA TRAFFIC LOOKUP COLLECTOR v1"));logw(LIT("Read-only source: "));line(source);line(LIT("Only NA_LE.haftlt is copied. Numbered map chunks and all other files are excluded."));ui();inventory();
 if(!stopped&&!logbad)ok=collect();line(ok?LIT("RESULT: SUCCESS"):LIT("RESULT: NOT COMPLETE; see errors above"));if(logbad)ok=0;CloseHandle(logh);logh=BAD;if(win)DestroyWindow(win);
 MessageBoxW(0,ok?LIT("NA_LE.haftlt copied and USB readback verified.\r\n\r\nBring back the Azera-navigation-map-backup folder\r\nfrom the USB, including report.txt."):logbad?LIT("USB report writing failed. Copy is not confirmed.\r\nCheck USB free space and keep all output\r\nin Azera-navigation-map-backup."):err==2||err==3?LIT("NA_LE.haftlt was not found on the headunit.\r\n\r\nNo substitute files were copied.\r\nBring back Azera-navigation-map-backup/report.txt\r\nfor the exact error and map file listing."):stopped?LIT("Copy stopped. A partial file may remain.\r\nKeep the Azera-navigation-map-backup folder and report."):LIT("Copy did not complete.\r\nThe report has the exact step and error.\r\nBring back the Azera-navigation-map-backup folder."),LIT("Azera Map Collector"),0);ExitThread(ok?0:1);
}
