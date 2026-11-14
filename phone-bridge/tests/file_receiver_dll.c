#include "../shared/file_transfer.h"
static AFReceiver receiver;
static ABAssembler assembler;
static uint8_t bytes[128*1024];static unsigned used,committed;
static int begin(void*c,uint32_t id,const char*n,uint32_t size){(void)c;(void)id;(void)n;used=committed=0;return size<=sizeof bytes;}
static int write_data(void*c,const uint8_t*p,unsigned n){(void)c;if(used+n>sizeof bytes)return 0;ab_copy(bytes+used,p,n);used+=n;return 1;}
static int commit(void*c){(void)c;committed=1;return 1;}
static void abort_data(void*c){(void)c;used=committed=0;}
static AFOps ops={0,begin,write_data,commit,abort_data};
__declspec(dllexport) void AFReset(void){ab_zero(&receiver,sizeof receiver);ab_zero(&assembler,sizeof assembler);used=committed=0;}
__declspec(dllexport) unsigned AFSend(const char*p,unsigned n,char*out){return af_receive(&receiver,&ops,1,p,n,out);}
__declspec(dllexport) unsigned AFCommitted(void){return committed;}
__declspec(dllexport) unsigned AFSize(void){return used;}
__declspec(dllexport) const uint8_t* AFBytes(void){return bytes;}
__declspec(dllexport) int AFFrame(const uint8_t*frame,char*out){int r=ab_assemble(&assembler,frame);return r==1?(int)af_receive(&receiver,&ops,1,(const char*)assembler.bytes,assembler.used,out):r;}
