/* Target-specific firmware-prefix reader. No write/format/vendor IOCTLs. */
#include "support.h"
#include "expected-driver.h"
extern int DeviceIoControl(H,U32,void*,U32,void*,U32,U32*,void*);
static unsigned char verifybuf[65536] __attribute__((aligned(32)));
static U32 crcTable[256];
typedef struct {U32 start,sectors,sg,status,callback;void*data;U32 bytes;} SG;
static int equal(const unsigned char*a,const unsigned char*b,U32 n){while(n--)if(*a++!=*b++)return 0;return 1;}
static void crcinit(void){U32 i,j,c;for(i=0;i<256;i++){c=i;for(j=0;j<8;j++)c=(c>>1)^((c&1)?0xedb88320u:0);crcTable[i]=c;}}
static U32 crc(U32 c,const unsigned char*p,U32 n){while(n--)c=crcTable[(c^*p++)&255]^(c>>8);return c;}
static int drivercheck(void){H h;U32 n,pos=0;int ok=1;h=CreateFileW(LIT("\\Windows\\moviDisk.dll"),0x80000000u,3,0,3,0x80,0);if(h==BAD){error(LIT("DRIVER OPEN FAILED"),LIT("moviDisk.dll"),GetLastError());return 0;}
 while(1){if(!ReadFile(h,buffer,sizeof buffer,&n,0)){ok=0;break;}if(!n)break;if(pos+n>sizeof expected_driver||!equal(buffer,expected_driver+pos,n)){ok=0;break;}pos+=n;}CloseHandle(h);if(pos!=sizeof expected_driver)ok=0;line(ok?LIT("Recovered driver byte-for-byte match: PASS"):LIT("DRIVER MISMATCH: raw reads refused"));return ok;}
static int readblock(H disk,U32 sector,U32 count,unsigned char*dest,int fill){SG req;U32 returned=0;int result;
 if(!count||count>128||sector>=0x1fffeu||count>0x1fffeu-sector){line(LIT("REFUSED out-of-prefix read"));return 0;}
 zero(&req,sizeof req);req.start=0xf0000000u|sector;req.sectors=count;req.sg=1;req.status=0xdeadbeefu;req.data=dest;req.bytes=count*512;
 memset(dest,fill,req.bytes);
 result=DeviceIoControl(disk,2,&req,sizeof req,0,0,&returned,0);
 if(!result||req.status){logw(LIT("READ FAILED sector="));logn(sector);logw(LIT(" status="));logn(req.status);logw(LIT(" error="));logn(GetLastError());line(LIT(""));return 0;}
 if(req.start!=(0xf0000000u|sector)||req.sectors!=count||req.sg!=1||req.callback||req.data!=dest||req.bytes!=count*512){line(LIT("READ REQUEST HEADER CHANGED: stopping"));return 0;}return 1;}
static int readtwice(H disk,U32 sector,U32 count){if(!readblock(disk,sector,count,buffer,0xa5)||!readblock(disk,sector,count,verifybuf,0x5a))return 0;if(!equal(buffer,verifybuf,count*512)){logw(LIT("READ MISMATCH OR INCOMPLETE TRANSFER sector="));logn(sector);line(LIT(""));return 0;}return 1;}
static int savebuffer(const W*name,U32 bytes){W path[260];H h;U32 written;int ok;if(!join(path,run,name))return 0;h=createout(path);if(h==BAD)return 0;ok=WriteFile(h,buffer,bytes,&written,0)&&written==bytes;if(ok)ok=FlushFileBuffers(h);CloseHandle(h);return ok;}
EXPORT void FirmwareEntry(void){W exe[260],name[16],path[260],progress[96];H disk=BAD,out=BAD;U32 i,created=0,sector=0,count,written,total=0,c=0xffffffffu,chunkcrc;int success=0,gate=0;unsigned char bom[2]={255,254};
 zero(exe,sizeof exe);if(!GetModuleFileNameW(0,exe,260)||!prefix(exe,LIT("\\DiskB\\"))){MessageBoxW(0,LIT("Run this utility from the USB drive DiskB."),LIT("Azera Firmware Reader"),0);ExitThread(1);return;}
 if(!CreateDirectoryW(LIT("\\DiskB\\Azera-firmware-backup"),0)&&GetLastError()!=183){MessageBoxW(0,LIT("Could not create USB output folder."),LIT("Azera Firmware Reader"),0);ExitThread(1);return;}
 for(i=1;i<10000;i++){name[0]=82;name[1]=117;name[2]=110;hex(name+3,i);join(run,LIT("\\DiskB\\Azera-firmware-backup"),name);if(CreateDirectoryW(run,0)){created=1;break;}if(GetLastError()!=183)break;}
 if(!created){MessageBoxW(0,LIT("Could not create a fresh USB result folder."),LIT("Azera Firmware Reader"),0);ExitThread(1);return;}
 join(path,run,LIT("report.txt"));logh=createout(path);if(logh==BAD){MessageBoxW(0,LIT("Could not create USB report."),LIT("Azera Firmware Reader"),0);ExitThread(1);return;}
 if(!WriteFile(logh,bom,2,&written,0)||written!=2){CloseHandle(logh);MessageBoxW(0,LIT("USB report write failed."),LIT("Azera Firmware Reader"),0);ExitThread(1);return;}if(!FlushFileBuffers(logh))logbad=1;
 line(LIT("Azera firmware-prefix reader v3. Aligned buffers, transfer checks, persistent log. No map partition reads."));
 ui();line(LIT("Progress window initialized."));crcinit();line(LIT("CRC table initialized."));
 line(LIT("Fixed physical prefix: sectors 0..0x1FFFD; 0x03FFFC00 bytes. Two reads compared per block."));
 if(!drivercheck()||stopped||logbad)goto done;
 {int(*version)(void*)=GetProcAddressW(GetModuleHandleW(LIT("coredll.dll")),LIT("GetVersionExW"));unsigned char v[276] __attribute__((aligned(8)));zero(v,sizeof v);*(U32*)v=sizeof v;if(!version||!version(v)||*(U32*)(v+4)!=6||*(U32*)(v+8)!=0){line(LIT("Unsupported OS: raw reads refused"));goto done;}}
 {int(*freeapi)(const W*,U64*,U64*,U64*)=GetProcAddressW(GetModuleHandleW(LIT("coredll.dll")),LIT("GetDiskFreeSpaceExW"));U64 avail,cap,free;if(!freeapi||!freeapi(LIT("\\DiskB"),&avail,&cap,&free)||avail<80ull*1024*1024){line(LIT("USB needs at least 80 MiB available; no raw reads started"));goto done;}}
 disk=CreateFileW(LIT("DSK1:"),0x80000000u,3,0,3,0,0);if(disk==BAD){error(LIT("DISK OPEN FAILED"),LIT("DSK1:"),GetLastError());goto done;}
 line(LIT("DSK1 opened read-only. Starting two configuration-sector reads."));
 pump(LIT("Checking firmware configuration sector..."));if(stopped||logbad||!readtwice(disk,0xbff,1))goto done;
 line(LIT("Configuration reads match. Saving probe."));
 if(!savebuffer(LIT("config-sector.bin"),512)){line(LIT("USB configuration save failed"));goto done;}
 /* OEM updater stores additive checksum at +0 and GFCB at +4. */
 if(*(U32*)(buffer+4)!=0x42434647u){line(LIT("Unexpected configuration marker: prefix dump refused. Keep probe results."));goto done;}
 {U32 sum=0,j;for(j=0;j<128;j++)sum+=((U32*)buffer)[j];if(sum){line(LIT("Configuration checksum is unexpected: prefix dump refused. Keep probe results."));goto done;}}
 gate=1;logw(LIT("GFCB confirmed. Image start="));logn(*(U32*)(buffer+0x4c));logw(LIT(" span="));logn(*(U32*)(buffer+0x50));logw(LIT(" entry="));logn(*(U32*)(buffer+0x54));line(LIT(""));if(logbad)goto done;
 join(path,run,LIT("firmware-prefix.bin"));out=createout(path);if(out==BAD){error(LIT("USB CREATE FAILED"),path,GetLastError());goto done;}
 while(sector<0x1fffeu&&!stopped&&!logbad){U32 p,j;const W*label=LIT("Reading firmware prefix. Sector 0x");for(p=0;label[p];p++)progress[p]=label[p];hex(progress+p,sector);pump(progress);if(stopped)break;
 count=0x1fffeu-sector;if(count>128)count=128;if(!readtwice(disk,sector,count))break;
 if(!WriteFile(out,buffer,count*512,&written,0)||written!=count*512){error(LIT("USB WRITE FAILED"),path,GetLastError());break;}
 chunkcrc=crc(0xffffffffu,buffer,count*512)^0xffffffffu;c=crc(c,buffer,count*512);total+=count*512;
 logw(LIT("BLOCK sector="));logn(sector);logw(LIT(" bytes="));logn(count*512);logw(LIT(" crc32="));logn(chunkcrc);line(LIT(""));sector+=count;
 }
 success=sector==0x1fffeu&&!stopped&&!logbad;
 done:
 if(out!=BAD){if(!FlushFileBuffers(out)){success=0;line(LIT("USB dump flush failed"));}if(!CloseHandle(out)){success=0;line(LIT("USB dump close failed"));}}if(disk!=BAD)CloseHandle(disk);
 logw(LIT("SUMMARY complete="));logn((U32)success);logw(LIT(" config_gate="));logn((U32)gate);logw(LIT(" bytes_saved="));logn(total);logw(LIT(" crc32="));logn(c^0xffffffffu);logw(LIT(" stopped="));logn(stopped);line(LIT(""));
 line(LIT("This region is a candidate firmware backup, not a complete recovery image. Nothing was flashed."));CloseHandle(logh);logh=BAD;if(win)DestroyWindow(win);
 MessageBoxW(0,success&&!logbad?LIT("Backup finished. Return Azera-firmware-backup to PC."):LIT("Backup stopped. Return folder and report to PC."),LIT("Azera Firmware Reader v3"),0);ExitThread(success&&!logbad?0:1);
}
