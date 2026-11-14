/* Private original/candidate USBD lifetime probe. No physical passthrough. */
#include "ce-cache.c"
#include "ce-io.h"
#ifdef CP_DETACH_ADAPTER_LAB
#include "ce-io.c"
#include "ce-usbd-detach.c"
#endif
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct{U32 bytes,vid,pid,release,dc,ds,dp,ic,is,ip;} SETTINGS;
extern U32 GetFileAttributesW(const W*);extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);extern U32 WaitForSingleObject(H,U32);extern void Sleep(U32);
extern U32 GetModuleFileNameW(H,W*,U32);extern H LoadLibraryW(const W*);extern int FreeLibrary(H);extern void*GetProcAddressW(H,const W*);
extern int32_t InterlockedExchange(volatile int32_t*,int32_t);extern int32_t InterlockedCompareExchange(volatile int32_t*,int32_t,int32_t);
static volatile int32_t stopping;
static U32 report[32]={0x44555a41,1};static CP_CE_FUNCS api;static CP_CE_BULK_PAIR pair;static H module,pin,device,in_pipe,out_pipe,transfer,worker;
static struct{uint8_t before[16],bytes[32768],after[16];} buffer;
#ifdef CP_DETACH_ADAPTER_LAB
static CP_CE_IO owned;static U32 read_result,read_count;
#endif
static void save(const W*path){H f;U32 n;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;WriteFile(f,report,sizeof report,&n,0);FlushFileBuffers(f);CloseHandle(f);}
static U32 word(const void*p){const uint8_t*b=p;return b[0]|(U32)b[1]<<8|(U32)b[2]<<16|(U32)b[3]<<24;}
static U32 early_code(void){static const U32 expected[]={0xe1a00005,0xeb0002d0,0xe1a04005,0xe3a0601f,0xe594301c,0xe3530000,0x11a00003,0x1bfffe6c,0xe2844004,0xe2566001,0x1afffff8,0xe3a06001,0xea000009};H usb=LoadLibraryW(L("usbd.dll"));uint8_t*code;U32 i,ok=0;
 if(!usb)return 0;code=(uint8_t*)GetProcAddressW(usb,L("HcdDeviceDetached"));if(code&&!((U32)code&3)){for(i=0;i<13&&word(code+0x20+i*4)==expected[i];i++);ok=i==13;}FreeLibrary(usb);return ok;
}
#ifdef CP_DETACH_ADAPTER_LAB
static H adapter_bulk(H pipe,void*callback,void*context,U32 flags,U32 length,void*bytes,U32 physical){H result;
 result=((H(*)(H,void*,void*,U32,U32,void*,U32))api.fn[28])(pipe,callback,context,flags,length,bytes,physical);
 report[7]=result!=0;if(result)report[8]=!((int(*)(H))api.fn[31])(result);save(L("\\DiskB\\detach-ready.bin"));return result;
}
#endif
static U32 submit(void*unused){U32 i;(void)unused;Sleep(100);
 for(i=0;i<16;i++)buffer.before[i]=buffer.after[i]=0xa5;for(i=0;i<sizeof buffer.bytes;i++)buffer.bytes[i]=0xa5;
#ifdef CP_DETACH_ADAPTER_LAB
 {CP_CE_FUNCS worker_api=api;worker_api.fn[28]=(void*)adapter_bulk;
  if(cp_ceio_bind(&owned,device,&worker_api,1)||cp_ceio_open(&owned,pair.in,pair.out))return 0;
  in_pipe=owned.in_pipe;out_pipe=owned.out_pipe;report[5]=in_pipe!=0;report[6]=out_pipe!=0;
  read_result=cp_ceio_read(&owned,buffer.bytes,sizeof buffer.bytes,30000,&read_count);return 0;
 }
#else
 in_pipe=((H(*)(H,const void*))api.fn[22])(device,pair.in);out_pipe=((H(*)(H,const void*))api.fn[22])(device,pair.out);report[5]=in_pipe!=0;report[6]=out_pipe!=0;
 if(in_pipe&&out_pipe){transfer=((H(*)(H,void*,void*,U32,U32,void*,U32))api.fn[28])(in_pipe,0,0,0x380,sizeof buffer.bytes,buffer.bytes,0);report[7]=transfer!=0;if(transfer)report[8]=!((int(*)(H))api.fn[31])(transfer);}
 save(L("\\DiskB\\detach-ready.bin"));
#ifdef CP_DETACH_POLLING_LAB
 while(!InterlockedCompareExchange(&stopping,0,0)){((int(*)(H))api.fn[31])(transfer);report[26]++;Sleep(1);}
#endif
 return 0;
#endif
}
static int removed(void*context,U32 code,void*a,void*b,void*c,void*d){U32 i,count=0,error=0;(void)context;(void)a;(void)b;(void)c;(void)d;if(code!=1)return 0;report[9]++;
 report[10]=in_pipe?word(in_pipe):0;
#ifdef CP_DETACH_ADAPTER_LAB
 cp_ceio_quiesce(&owned);
#endif
 InterlockedExchange(&stopping,1);report[21]=worker&&WaitForSingleObject(worker,2000)==0;
#ifdef CP_DETACH_ADAPTER_LAB
 if(report[21]){U32 result;transfer=owned.pending;report[11]=transfer?word(transfer):0;report[12]=report[11]==0x6e725453;
  report[15]=transfer&&((int(*)(H))api.fn[31])(transfer);report[16]=read_count==0;for(i=0;i<sizeof buffer.bytes;i++)if(buffer.bytes[i]!=0xa5)report[16]=0;report[17]=read_result;report[23]=read_result;
  result=cp_ce_usbd_detach(&owned);report[18]=owned.pending==0;report[19]=owned.in_pipe==0;report[20]=owned.out_pipe==0;
  report[28]=word(in_pipe);report[29]=word(out_pipe);report[27]=result==0;report[31]=owned.device==0&&!owned.opened&&!owned.retained;
 }
#else
 /* Stock USBD has already invalidated pipes before this callback. Do not
  * dereference or pass its already-reclaimed transfer handle to any API. */
 if(report[21]&&in_pipe&&report[10]==0x70695053&&transfer){report[11]=word(transfer);report[12]=report[11]==0x6e725453;
  if(report[12]){report[13]=((int(*)(H))api.fn[31])(transfer);report[14]=((int(*)(H,U32))api.fn[34])(transfer,0x100);report[15]=((int(*)(H))api.fn[31])(transfer);
   if(report[15]){report[16]=((int(*)(H,U32*,U32*))api.fn[32])(transfer,&count,&error);report[17]=error;report[18]=((int(*)(H))api.fn[35])(transfer);if(report[18])transfer=0;}
   report[19]=((int(*)(H))api.fn[25])(in_pipe);report[28]=word(in_pipe);if(report[28]==0xdeaddead)in_pipe=0;
   report[20]=((int(*)(H))api.fn[25])(out_pipe);report[29]=word(out_pipe);if(report[29]==0xdeaddead)out_pipe=0;
  }
 }
#endif
 if(worker&&report[21]){CloseHandle(worker);worker=0;}
 report[24]=1;report[30]=1;for(i=0;i<16;i++)if(buffer.before[i]!=0xa5||buffer.after[i]!=0xa5)report[30]=0;
 if(pin&&report[21]){report[22]=FreeLibrary(pin);pin=0;}
 /* ClosePipe returns HCD status after retiring USBD storage, even when HCD
  * returns false because the port is gone. Inspect still-allocated free-list
  * markers within this notification only; never replay the consumed handles. */
#ifndef CP_DETACH_ADAPTER_LAB
 report[27]=report[12]&&report[15]&&report[16]&&report[18]&&report[28]==0xdeaddead&&report[29]==0xdeaddead&&report[21]&&report[22];
#endif
 save(L("\\DiskB\\detach-observed.bin"));return 1;
}
int DllEntry(H instance,U32 reason,void*reserved){(void)reserved;if(reason==1)module=instance;return 1;}
int USBDeviceAttach(H dev,const CP_CE_FUNCS*functions,const void*iface,const W*id,int*accept,const SETTINGS*settings,U32 reserved){CP_CE_MATCH match={0x05ac,0x12af,0x7ffe,6,1,0,255,254,2,0x85,4};const void*info;W path[260];U32 i,n;(void)id;(void)reserved;
 if(!accept)return 0;*accept=0;if(GetFileAttributesW(L("\\DiskB\\DETACH-LAB.marker"))==0xffffffffu||!settings||settings->bytes<40||settings->vid!=0x05ac||settings->pid!=0x12af||settings->release!=0x7ffe||iface||!functions||functions->bytes<sizeof api)return 0;
 for(i=0;i<sizeof api;i++)((uint8_t*)&api)[i]=((const uint8_t*)functions)[i];device=dev;info=((const void*(*)(H))api.fn[12])(device);report[2]=cp_ce_cache_bulk(info,&match,&pair)==0;if(!report[2])return 0;
 report[25]=early_code();
#ifdef CP_DETACH_ADAPTER_LAB
 report[25]=cp_ce_usbd_early(&api);if(!report[25])return 0;
#endif
#ifdef CP_DETACH_POLLING_LAB
 if(!report[25])return 0;
#endif
 n=GetModuleFileNameW(module,path,260);if(!n||n>=260)return 0;pin=LoadLibraryW(path);if(!pin)return 0;
 report[3]=((int(*)(H,void*,void*))api.fn[2])(device,(void*)removed,0)!=0;if(!report[3]){FreeLibrary(pin);pin=0;return 0;}
 worker=CreateThread(0,0,submit,0,0,0);report[4]=worker!=0;if(!worker)return 0;*accept=1;return 1;
}
