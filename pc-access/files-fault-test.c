/* Explicit CE fault fixtures; real CE filesystem is exercised separately. */
#include "ce-files.c"
#define W(s) ((const uint16_t*)L##s)
static AZPC_FILES fs;static AZPC_LIST listing;static uint8_t data[64];
static uint32_t fail_create,fail_read,fail_close,fail_findclose,fail_write,fail_flush,fail_move,fail_delete,fail_next,last,creates,reads,writes,closes,deletes,moves;
AZPC_H CreateFileW(const uint16_t*p,uint32_t a,uint32_t b,void*c,uint32_t d,uint32_t e,AZPC_H f){(void)p;(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;creates++;last=5;return fail_create?(AZPC_H)0xffffffffu:(AZPC_H)100;}
int CloseHandle(AZPC_H h){(void)h;closes++;last=5;return !fail_close;}
AZPC_H FindFirstFileW(const uint16_t*p,void*out){AZPC_FIND*f=out;(void)p;azpc_zero(f,sizeof(*f));f->name[0]='a';return (AZPC_H)20;}
int FindNextFileW(AZPC_H h,void*out){(void)h;(void)out;last=fail_next?5:18;return 0;}
int FindClose(AZPC_H h){(void)h;last=5;return !fail_findclose;}
uint32_t GetFileAttributesW(const uint16_t*p){(void)p;last=2;return 0xffffffffu;}
uint32_t GetLastError(void){return last;}
void SetLastError(uint32_t n){last=n;}
uint32_t SetFilePointer(AZPC_H h,int32_t low,int32_t*high,uint32_t whence){(void)h;(void)high;(void)whence;return (uint32_t)low;}
int ReadFile(AZPC_H h,void*out,uint32_t cap,uint32_t*n,void*o){uint32_t i;(void)h;(void)o;reads++;last=5;*n=cap<3?cap:3;for(i=0;i<*n;i++)((uint8_t*)out)[i]=7;return !fail_read;}
int WriteFile(AZPC_H h,const void*p,uint32_t n,uint32_t*got,void*o){(void)h;(void)p;(void)o;writes++;*got=fail_write?n-1:n;last=112;return 1;}
int FlushFileBuffers(AZPC_H h){(void)h;last=112;return !fail_flush;}
int MoveFileW(const uint16_t*a,const uint16_t*b){(void)a;(void)b;moves++;last=5;return !fail_move;}
int DeleteFileW(const uint16_t*p){(void)p;deletes++;last=5;return !fail_delete;}
static void seed(void){azpc_zero(&fs,sizeof fs);fail_create=fail_read=fail_close=fail_findclose=fail_write=fail_flush=fail_move=fail_delete=fail_next=last=creates=reads=writes=closes=deletes=moves=0;}
static int clean(void){uint32_t i;for(i=0;i<sizeof fs;i++)if(((uint8_t*)&fs)[i])return 0;return 1;}
static int upload(void){return azpc_upload_begin(&fs,W("\\DiskA3\\file"),3,99)==0;}
uint32_t Run(void){uint32_t bits=0,n=0,i;seed();
 if(azpc_path_valid(W("\\"))&&azpc_path_valid(W("\\Windows\\file"))&&azpc_path_valid(W("\\DiskA3\\.hidden"))&&!azpc_path_valid(W("\\DiskB\\.. \\a"))&&!azpc_path_valid(W("\\DiskB\\a."))&&!azpc_path_valid(W("\\DiskB\\a\\")))bits|=1;
 if(!azpc_files_list(&fs,W("\\"),0,&listing)&&listing.count==1&&!listing.more&&!fs.find)bits|=2;
 seed();fail_findclose=1;if(azpc_files_list(&fs,W("\\"),0,&listing)==AZPC_IO&&fs.find&&listing.count==0&&azpc_files_read(&fs,W("\\file"),0,data,64,&n)==AZPC_BUSY){fail_findclose=0;if(!azpc_files_close(&fs)&&clean())bits|=4;}
 seed();fail_read=1;if(azpc_files_read(&fs,W("\\file"),0,data,64,&n)==AZPC_IO&&!n&&!fs.file){for(i=0;i<64&&!data[i];i++);if(i==64)bits|=8;}
 seed();fail_close=1;if(azpc_files_read(&fs,W("\\file"),0,data,64,&n)==AZPC_IO&&fs.file&&!n&&azpc_files_list(&fs,W("\\"),0,&listing)==AZPC_BUSY){fail_close=0;if(!azpc_files_close(&fs)&&clean())bits|=16;}
 seed();fail_create=1;if(azpc_upload_begin(&fs,W("\\file"),3,99)==AZPC_IO&&!fs.upload&&!fs.file&&!fs.final[0]&&!fs.temporary[0])bits|=32;
 seed();upload();fail_write=1;if(azpc_upload_write(&fs,99,data,3)==AZPC_IO&&fs.upload==3&&azpc_upload_commit(&fs,99)==AZPC_INVALID&&!azpc_files_close(&fs)&&deletes==1&&!moves&&clean())bits|=64;
 seed();upload();azpc_upload_write(&fs,99,data,3);fail_flush=1;if(azpc_upload_commit(&fs,99)==AZPC_IO&&fs.file&&fs.upload==1&&!closes){fail_flush=0;if(!azpc_upload_commit(&fs,99)&&moves==1&&clean())bits|=128;}
 seed();upload();azpc_upload_write(&fs,99,data,3);fail_close=1;if(azpc_upload_commit(&fs,99)==AZPC_IO&&fs.file&&fs.upload==3&&!moves){fail_close=0;if(!azpc_files_close(&fs)&&deletes==1&&clean())bits|=256;}
 seed();upload();azpc_upload_write(&fs,99,data,3);fail_move=1;if(azpc_upload_commit(&fs,99)==AZPC_IO&&!fs.file&&fs.upload==2){fail_move=0;if(!azpc_upload_commit(&fs,99)&&moves==2&&closes==1&&clean())bits|=512;}
 seed();upload();fail_delete=1;if(azpc_files_close(&fs)==AZPC_IO&&!fs.file&&fs.upload){fail_delete=0;if(!azpc_files_close(&fs)&&deletes==2&&clean())bits|=1024;}
 seed();if(azpc_files_read(&fs,W("\\file"),0,data,32769,&n)==AZPC_INVALID&&!creates&&azpc_upload_begin(&fs,W("\\..\\file"),0,1)==AZPC_INVALID&&!creates)bits|=2048;
 seed();upload();if(azpc_upload_write(&fs,98,data,3)==AZPC_INVALID&&azpc_upload_write(&fs,99,data,4)==AZPC_LIMIT&&azpc_upload_commit(&fs,99)==AZPC_LIMIT&&!writes&&!moves&&!azpc_files_close(&fs))bits|=4096;
 seed();fail_next=1;if(azpc_files_list(&fs,W("\\"),0,&listing)==AZPC_IO&&!listing.count&&!fs.find&&fs.os_error==5)bits|=8192;
 return bits;}
