/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
 * See LICENSE/NOTICE. CE-specific owned IO for the receiver's USB adapter.
 * Uses the original usbd.dll USB_FUNCS ABI, not desktop WinUSB/libusb. */
#include "ce-io.h"
extern uint32_t GetTickCount(void);
extern void Sleep(uint32_t);
extern uint32_t GetLastError(void);
extern void SetLastError(uint32_t);
extern int32_t InterlockedCompareExchange(volatile int32_t*,int32_t,int32_t);
extern int32_t InterlockedExchange(volatile int32_t*,int32_t);
typedef CPIO_HANDLE (*IO_OPEN)(CPIO_HANDLE,const void*);
typedef CPIO_HANDLE (*IO_BULK)(CPIO_HANDLE,void*,void*,uint32_t,uint32_t,void*,uint32_t);
typedef CPIO_HANDLE (*IO_CONTROL)(CPIO_HANDLE,void*,void*,uint32_t,const CPIO_REQUEST*,void*,uint32_t);
typedef CPIO_HANDLE (*IO_ALT)(CPIO_HANDLE,void*,void*,uint32_t,uint8_t,uint8_t);
typedef int32_t (*IO_COMPLETE)(CPIO_HANDLE);
typedef int32_t (*IO_STATUS)(CPIO_HANDLE,uint32_t*,uint32_t*);
typedef int32_t (*IO_ABORT)(CPIO_HANDLE,uint32_t);
typedef int32_t (*IO_CLOSE)(CPIO_HANDLE);
#define IO_FN(c,n,t) ((t)(c)->api.fn[(n)-1])
#define IO_MAGIC 0x4f494341u
enum {IO_NOWAIT=0x100,IO_IN=0x80,IO_SHORT=0x200};
_Static_assert(sizeof(CP_CE_FUNCS)==172,"original ARM CE function table");
_Static_assert(sizeof(CPIO_REQUEST)==8,"USB control setup ABI");
static void io_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void io_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static uint32_t io_le16(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8;}
static int io_cancelled(CP_CE_IO*c){return InterlockedCompareExchange(&c->cancelled,0,0)!=0;}
static int io_quiescing(CP_CE_IO*c){return InterlockedCompareExchange(&c->cancelled,0,0)==2;}
static uint32_t io_handoff(CP_CE_IO*c){c->retained=1;c->error=0x2006;return CPIO_RETAINED;}
static uint32_t io_enter(CP_CE_IO*c){if(!c||c->magic!=IO_MAGIC)return CPIO_INVALID;
 if(InterlockedCompareExchange(&c->busy,1,0))return CPIO_BUSY;return CPIO_OK;}
static uint32_t io_leave(CP_CE_IO*c,uint32_t r){InterlockedExchange(&c->busy,0);return r;}
static uint32_t io_ready(CP_CE_IO*c){if(c->retained||c->pending)return CPIO_RETAINED;if(!c->device)return CPIO_NOT_READY;if(io_cancelled(c))return CPIO_CANCELLED;return CPIO_OK;}
static int io_timeout(uint32_t n){return n>=1&&n<=30000;}
/* Caller buffers may not overlap any context storage; that storage can be
 * asynchronously owned even when the public call returns RETAINED. */
static int io_external(CP_CE_IO*c,const void*p,uint32_t n){uintptr_t a=(uintptr_t)p,b=(uintptr_t)c;
 if(!p||n>(uint32_t)(UINTPTR_MAX-a))return 0;return a+n<=b||a>=b+sizeof(*c);}
static int io_separate(const void*a,uint32_t an,const void*b,uint32_t bn){uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
 if(an>UINTPTR_MAX-x||bn>UINTPTR_MAX-y)return 0;return x+an<=y||y+bn<=x;}
static uint32_t io_finish(CP_CE_IO*c,CPIO_HANDLE transfer,uint32_t timeout,uint32_t limit,uint32_t*out){
 uint32_t start=GetTickCount(),count=0,error=0,reason=CPIO_OK;int32_t ok;*out=0;c->last_bytes=0;
 if(!transfer){c->error=GetLastError();return CPIO_IO;}
 c->pending=transfer;c->requested=limit;c->aborting=0;
 for(;;){
  if(io_quiescing(c))return io_handoff(c);
  if(IO_FN(c,32,IO_COMPLETE)(transfer))break;
  if(io_cancelled(c)){reason=CPIO_CANCELLED;break;}
  if((uint32_t)(GetTickCount()-start)>=timeout){reason=CPIO_TIMEOUT;break;}Sleep(5);
 }
 if(io_quiescing(c))return io_handoff(c);
 if(io_cancelled(c)&&reason==CPIO_OK)reason=CPIO_CANCELLED;
 if(reason!=CPIO_OK){
  c->aborting=1;SetLastError(0);IO_FN(c,35,IO_ABORT)(transfer,IO_NOWAIT);start=GetTickCount();
  for(;;){if(io_quiescing(c))return io_handoff(c);if(IO_FN(c,32,IO_COMPLETE)(transfer)||(uint32_t)(GetTickCount()-start)>=500)break;Sleep(5);}
  if(io_quiescing(c))return io_handoff(c);
  if(!IO_FN(c,32,IO_COMPLETE)(transfer)){c->retained=1;c->error=0x2001;return CPIO_RETAINED;}
 }
 if(io_quiescing(c))return io_handoff(c);
 ok=IO_FN(c,33,IO_STATUS)(transfer,&count,&error);c->last_bytes=count;c->error=error;
 if(io_quiescing(c))return io_handoff(c);
 if(!IO_FN(c,36,IO_CLOSE)(transfer)){c->retained=1;c->error=0x2003;return CPIO_RETAINED;}
 c->pending=0;c->aborting=0;
 if(reason!=CPIO_OK)return reason;
 if(!ok||error||count>limit){if(!error)c->error=0x2004;return CPIO_IO;}
 /* A detach/cancel at the closure boundary must not publish old payload. */
 if(io_cancelled(c))return CPIO_CANCELLED;*out=count;return CPIO_OK;
}
uint32_t cp_ceio_bind(CP_CE_IO*c,CPIO_HANDLE device,const CP_CE_FUNCS*api,uint32_t epoch){
 static const uint8_t needed[]={14,16,23,26,29,32,33,35,36};uint32_t i,r;
 if(!c||!device||!api||api->bytes<148||!epoch||!io_external(c,api,api->bytes<sizeof c->api?api->bytes:sizeof c->api))return CPIO_INVALID;
 for(i=0;i<sizeof needed;i++)if(!api->fn[needed[i]-1])return CPIO_INVALID;
 if(c->magic&&c->magic!=IO_MAGIC)return CPIO_INVALID;
 /* First bind requires zero-initialized static storage supplied by the owner. */
 if(!c->magic){if(c->busy)return CPIO_BUSY;c->magic=IO_MAGIC;}
 r=io_enter(c);if(r)return r;
 if(c->device||c->pending||c->in_pipe||c->out_pipe||c->retained)return io_leave(c,CPIO_RETAINED);
 if(epoch==c->epoch)return io_leave(c,CPIO_INVALID);
 io_zero(&c->api,sizeof c->api);io_copy(&c->api,api,api->bytes<sizeof c->api?api->bytes:sizeof c->api);
 c->device=device;c->epoch=epoch;c->error=c->last_bytes=c->requested=c->aborting=c->opened=0;
 InterlockedExchange(&c->cancelled,0);return io_leave(c,CPIO_OK);
}
static int io_endpoint(const uint8_t*p,int in){uint32_t mps;if(!p||p[0]!=7||p[1]!=5||p[3]!=2||(p[2]&0x70)||!(p[2]&15)||!!(p[2]&0x80)!=in)return 0;
 mps=io_le16(p+4);return mps==8||mps==16||mps==32||mps==64||mps==512;}
uint32_t cp_ceio_open(CP_CE_IO*c,const uint8_t*in,const uint8_t*out){uint32_t r=io_enter(c);if(r)return r;
 r=io_ready(c);if(r)return io_leave(c,r);
 if(c->opened||c->in_pipe||c->out_pipe)return io_leave(c,CPIO_NOT_READY);
 if(!io_external(c,in,7)||!io_external(c,out,7)||!io_endpoint(in,1)||!io_endpoint(out,0))return io_leave(c,CPIO_INVALID);
 io_copy(c->in_desc,in,7);io_copy(c->out_desc,out,7);
 c->in_pipe=IO_FN(c,23,IO_OPEN)(c->device,c->in_desc);
 if(c->in_pipe)c->out_pipe=IO_FN(c,23,IO_OPEN)(c->device,c->out_desc);
 if(!c->in_pipe||!c->out_pipe||io_cancelled(c)){
  if(c->in_pipe){if(IO_FN(c,26,IO_CLOSE)(c->in_pipe))c->in_pipe=0;else c->retained=1;}
  if(c->out_pipe){if(IO_FN(c,26,IO_CLOSE)(c->out_pipe))c->out_pipe=0;else c->retained=1;}
  return io_leave(c,c->retained?CPIO_RETAINED:io_cancelled(c)?CPIO_CANCELLED:CPIO_IO);
 }
 c->opened=1;return io_leave(c,CPIO_OK);
}
uint32_t cp_ceio_write(CP_CE_IO*c,const uint8_t*data,uint32_t length,uint32_t timeout){uint32_t r=io_enter(c),got=0;if(r)return r;
 r=io_ready(c);if(r)return io_leave(c,r);
 if(c->opened!=1)return io_leave(c,CPIO_NOT_READY);
 if(!length||length>sizeof c->tx||!io_external(c,data,length)||!io_timeout(timeout))return io_leave(c,CPIO_INVALID);
 io_copy(c->tx,data,length);
 r=io_finish(c,IO_FN(c,29,IO_BULK)(c->out_pipe,0,0,IO_NOWAIT,length,c->tx,0),timeout,length,&got);
 if(!r&&got!=length){c->error=0x2005;r=CPIO_IO;}
 /* Match upstream UsbStream::with_zlp. No second bulk write until the first
  * transfer is completely retired. Never retry a partial/ambiguous write. */
 if(!r&&length%io_le16(c->out_desc+4)==0){r=io_finish(c,IO_FN(c,29,IO_BULK)(c->out_pipe,0,0,IO_NOWAIT,0,c->tx,0),timeout,0,&got);}
 return io_leave(c,r);
}
uint32_t cp_ceio_read(CP_CE_IO*c,uint8_t*data,uint32_t capacity,uint32_t timeout,uint32_t*received){uint32_t r,got=0;
 if(!c||!received||!io_external(c,received,4)||(data&&!io_separate(data,capacity,received,4)))return CPIO_INVALID;*received=0;r=io_enter(c);if(r)return r;
 r=io_ready(c);if(r)return io_leave(c,r);
 if(c->opened!=1)return io_leave(c,CPIO_NOT_READY);
 if(!capacity||capacity>sizeof c->rx||!io_external(c,data,capacity)||!io_separate(data,capacity,received,4)||!io_timeout(timeout))return io_leave(c,CPIO_INVALID);
 r=io_finish(c,IO_FN(c,29,IO_BULK)(c->in_pipe,0,0,IO_NOWAIT|IO_IN|IO_SHORT,capacity,c->rx,0),timeout,capacity,&got);
 if(!r){io_copy(data,c->rx,got);*received=got;}return io_leave(c,r);
}
uint32_t cp_ceio_open_interrupt(CP_CE_IO*c,const uint8_t*in){uint32_t r=io_enter(c),mps;if(r)return r;
 r=io_ready(c);if(r)return io_leave(c,r);
 if(c->opened||c->in_pipe||c->out_pipe)return io_leave(c,CPIO_NOT_READY);
 if(!io_external(c,in,7)||in[0]!=7||in[1]!=5||!(in[2]&128)||(in[2]&0x70)||!(in[2]&15)||in[3]!=3||!in[6]||!c->api.fn[29])return io_leave(c,CPIO_INVALID);
 mps=io_le16(in+4);if(!(mps&0x7ff)||(mps&0x7ff)>1024||(mps&0xe000)||(mps&0x1800)==0x1800)return io_leave(c,CPIO_INVALID);
 io_copy(c->in_desc,in,7);c->in_pipe=IO_FN(c,23,IO_OPEN)(c->device,c->in_desc);
 if(!c->in_pipe)return io_leave(c,CPIO_IO);
 if(io_cancelled(c)){if(IO_FN(c,26,IO_CLOSE)(c->in_pipe))c->in_pipe=0;else c->retained=1;return io_leave(c,c->retained?CPIO_RETAINED:CPIO_CANCELLED);}
 c->opened=2;return io_leave(c,CPIO_OK);
}
uint32_t cp_ceio_interrupt_read(CP_CE_IO*c,uint8_t*data,uint32_t capacity,uint32_t timeout,uint32_t*received){uint32_t r,got=0;
 if(!c||!received||!io_external(c,received,4)||(data&&!io_separate(data,capacity,received,4)))return CPIO_INVALID;*received=0;r=io_enter(c);if(r)return r;
 r=io_ready(c);if(r)return io_leave(c,r);
 if(c->opened!=2)return io_leave(c,CPIO_NOT_READY);
 if(!capacity||capacity>1024||!io_external(c,data,capacity)||!io_timeout(timeout))return io_leave(c,CPIO_INVALID);
 r=io_finish(c,IO_FN(c,30,IO_BULK)(c->in_pipe,0,0,IO_NOWAIT|IO_IN|IO_SHORT,capacity,c->rx,0),timeout,capacity,&got);
 if(!r){io_copy(data,c->rx,got);*received=got;}return io_leave(c,r);
}
uint32_t cp_ceio_control(CP_CE_IO*c,const CPIO_REQUEST*request,uint8_t*data,uint32_t capacity,uint32_t timeout,uint32_t*received){uint32_t r,got=0,len;
 if(!c||!received||!io_external(c,received,4)||(request&&!io_separate(request,sizeof(*request),received,4))||(data&&!io_separate(data,capacity,received,4)))return CPIO_INVALID;*received=0;r=io_enter(c);if(r)return r;
 r=io_ready(c);if(r)return io_leave(c,r);
 if(!request||!io_external(c,request,sizeof(*request))||!io_timeout(timeout))return io_leave(c,CPIO_INVALID);len=request->length;
 /* Configuration changes must use the enumeration preference/reset owner.
  * SET_INTERFACE has its own published function-table entry below. */
 if((request->type&0x60)==0&&(request->request==9||request->request==11))return io_leave(c,CPIO_INVALID);
 if(request->type==0xc0&&request->request==0x52&&request->index==4&&(c->opened||c->in_pipe||c->out_pipe))return io_leave(c,CPIO_INVALID);
 if(len>sizeof c->control||len>capacity||(len&&(!io_external(c,data,len)||!io_separate(data,len,received,4))))return io_leave(c,CPIO_INVALID);
 io_copy(&c->request,request,sizeof c->request);io_zero(c->control,sizeof c->control);
 if(!(c->request.type&0x80)&&len)io_copy(c->control,data,len);
 r=io_finish(c,IO_FN(c,14,IO_CONTROL)(c->device,0,0,IO_NOWAIT|((c->request.type&0x80)?IO_IN:0),&c->request,len?c->control:0,0),timeout,len,&got);
 if(!r){if(c->request.type&0x80)io_copy(data,c->control,got);else if(got!=len)r=CPIO_IO;if(!r)*received=got;}
 return io_leave(c,r);
}
uint32_t cp_ceio_expose_carplay(CP_CE_IO*c,uint32_t timeout,uint32_t*reply){CPIO_REQUEST request={0xc0,0x52,0,4,1};uint8_t byte=0;uint32_t got=0,r;
 if(!c||!reply||!io_external(c,reply,4))return CPIO_INVALID;*reply=0xffffffffu;
 r=cp_ceio_control(c,&request,&byte,1,timeout,&got);if(!r){if(got!=1)return CPIO_IO;*reply=byte;}return r;
}
uint32_t cp_ceio_set_alt(CP_CE_IO*c,uint32_t number,uint32_t alt,uint32_t timeout){uint32_t r=io_enter(c),got=0;if(r)return r;
 r=io_ready(c);if(r)return io_leave(c,r);
 if(c->opened||c->in_pipe||c->out_pipe||number>255||alt>255||!io_timeout(timeout))return io_leave(c,CPIO_INVALID);
 r=io_finish(c,IO_FN(c,16,IO_ALT)(c->device,0,0,IO_NOWAIT,(uint8_t)number,(uint8_t)alt),timeout,0,&got);return io_leave(c,r);
}
void cp_ceio_cancel(CP_CE_IO*c){if(c&&c->magic==IO_MAGIC)InterlockedCompareExchange(&c->cancelled,1,0);}
void cp_ceio_quiesce(CP_CE_IO*c){if(c&&c->magic==IO_MAGIC)InterlockedExchange(&c->cancelled,2);}
static uint32_t io_retire(CP_CE_IO*c){
 if(c->pending){
  if(!IO_FN(c,32,IO_COMPLETE)(c->pending))return CPIO_RETAINED;
  if(!IO_FN(c,36,IO_CLOSE)(c->pending))return CPIO_RETAINED;
  c->pending=0;c->aborting=0;
 }
 if(c->in_pipe){if(!IO_FN(c,26,IO_CLOSE)(c->in_pipe))return CPIO_RETAINED;c->in_pipe=0;}
 if(c->out_pipe){if(!IO_FN(c,26,IO_CLOSE)(c->out_pipe))return CPIO_RETAINED;c->out_pipe=0;}
 c->retained=c->opened=0;c->device=0;return CPIO_OK;
}
uint32_t cp_ceio_close(CP_CE_IO*c){uint32_t r;cp_ceio_cancel(c);r=io_enter(c);if(r)return r;r=io_retire(c);if(r)c->retained=1;return io_leave(c,r);}
uint32_t cp_ceio_reap(CP_CE_IO*c){uint32_t r=io_enter(c);if(r)return r;
 if(!io_cancelled(c))return io_leave(c,CPIO_INVALID);r=io_retire(c);if(r)c->retained=1;return io_leave(c,r);}
