#include "ce-files.h"
#define W(s) ((const uint16_t*)L##s)
extern uint32_t GetFileAttributesW(const uint16_t*);
extern AZPC_H CreateFileW(const uint16_t*,uint32_t,uint32_t,void*,uint32_t,uint32_t,AZPC_H);
extern int WriteFile(AZPC_H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(AZPC_H);
extern int CloseHandle(AZPC_H);
extern void ExitThread(uint32_t);
static AZPC_FILES fs;static AZPC_LIST list;static uint8_t data[32768];static uint32_t results[32]={0x50465a41,1};
static int save(const uint16_t*path,const void*p,uint32_t bytes){AZPC_H f;uint32_t n=0;int ok;f=CreateFileW(path,0x40000000u,0,0,2,0,0);if(f==(AZPC_H)0xffffffffu)return 0;ok=WriteFile(f,p,bytes,&n,0)&&n==bytes;FlushFileBuffers(f);CloseHandle(f);return ok;}
void CollectorEntry(void){uint32_t n,i,r;uint64_t offset=0;static const uint16_t done[]=L"\xfeffnative PC files complete";
 if(GetFileAttributesW(W("\\DiskB\\AZERA-PC-FILES-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 results[2]=azpc_files_list(&fs,W("\\"),0,&list)==0&&list.count>0;
 results[3]=azpc_files_list(&fs,W("\\DiskB"),0,&list)==0&&list.count==32&&list.more;
 results[4]=azpc_files_list(&fs,W("\\DiskB"),32,&list)==0&&list.count==32&&list.more;
 results[5]=azpc_upload_begin(&fs,W("\\DiskB\\pc-\u8cc7\u6599.bin"),131333,101)==0;
 /* Upload and reads are serialized on separate owner contexts. */
 if(results[5]){AZPC_FILES reader={0};for(i=0;i<5;i++){
  r=azpc_files_read(&reader,W("\\DiskB\\pc-input.bin"),offset,data,sizeof data,&n);if(r||!n||azpc_upload_write(&fs,101,data,n))break;offset+=n;
 }results[6]=i==5&&offset==131333&&azpc_files_close(&reader)==0;results[7]=results[6]&&azpc_upload_commit(&fs,101)==0;}
 results[8]=azpc_files_read(&fs,W("\\DiskB\\pc-\u8cc7\u6599.bin"),19,data,31,&n)==0&&n==31;
 for(i=0;i<31&&results[8];i++)if(data[i]!=(uint8_t)((19+i)*37+11))results[8]=0;
 results[9]=azpc_upload_begin(&fs,W("\\DiskB\\pc-\u8cc7\u6599.bin"),0,102)==AZPC_EXISTS;
 results[10]=azpc_upload_begin(&fs,W("\\DiskB\\cancelled.bin"),100,103)==0&&azpc_upload_write(&fs,103,data,31)==0;
 results[11]=azpc_files_close(&fs)==0&&GetFileAttributesW(W("\\DiskB\\cancelled.bin"))==0xffffffffu&&GetFileAttributesW(W("\\DiskB\\cancelled.bin.azpc-00000067.tmp"))==0xffffffffu;
 results[12]=!azpc_path_valid(W("\\DiskB\\..\\Windows\\file"))&&!azpc_path_valid(W("\\DiskB\\.. \\Windows"))&&!azpc_path_valid(W("\\DiskB\\COM1:"))&&!azpc_path_valid(W("\\\\server\\share"))&&!azpc_path_valid(W("relative"));
 results[13]=azpc_upload_begin(&fs,W("\\DiskB\\short.bin"),100,104)==0&&azpc_upload_write(&fs,104,data,31)==0&&azpc_upload_commit(&fs,104)==AZPC_LIMIT&&azpc_files_close(&fs)==0;
 results[14]=azpc_upload_begin(&fs,W("\\DiskB\\wrong-token.bin"),31,105)==0&&azpc_upload_write(&fs,106,data,31)==AZPC_INVALID&&azpc_files_close(&fs)==0;
 results[15]=azpc_files_read(&fs,W("\\DiskB\\pc-input.bin"),131333,data,10,&n)==0&&n==0;
 results[16]=azpc_files_close(&fs)==0;results[17]=fs.file==0&&fs.find==0&&!fs.upload;results[18]=(uint32_t)offset;
 if(save(W("\\DiskB\\pc-files-info.bin"),results,sizeof results))save(W("\\DiskB\\pc-files-result.txt"),done,sizeof done-2);ExitThread(0);
}
