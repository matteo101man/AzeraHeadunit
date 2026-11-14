/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-owner.h"
extern void*CreateMutexW(void*,int,const uint16_t*);
extern void*CreateEventW(void*,int,int,const uint16_t*);
extern int EventModify(void*,uint32_t);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);extern int CloseHandle(void*);
extern void*CreateThread(void*,uint32_t,uint32_t(*)(void*),void*,uint32_t,uint32_t*);
extern uint32_t GetModuleFileNameW(void*,uint16_t*,uint32_t);
extern void*LoadLibraryW(const uint16_t*);extern int FreeLibrary(void*);
extern void*LocalAlloc(uint32_t,uint32_t);extern void*LocalFree(void*);
extern int32_t InterlockedCompareExchange(volatile int32_t*,int32_t,int32_t);
extern int32_t InterlockedExchange(volatile int32_t*,int32_t);
extern void Sleep(uint32_t);
typedef struct{CP_CE_OWNER*owner;uint32_t epoch;} OWNER_COOKIE;
#define OWNER_MAGIC 0x4e574f43u
static int owner_separate(const void*a,uint32_t an,const void*b,uint32_t bn){uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
 return an<=UINTPTR_MAX-x&&bn<=UINTPTR_MAX-y&&(x+an<=y||y+bn<=x);
}
static uint32_t owner_lock(CP_CE_OWNER*c,uint32_t wait){uint32_t r=WaitForSingleObject(c->mutex,wait);return r==0||r==0x80;}
int cp_ce_owner_stopped(CP_CE_OWNER*c){return !c||c->magic!=OWNER_MAGIC||InterlockedCompareExchange(&c->stop,0,0)!=0;}
static uint32_t owner_worker(void*p){CP_CE_OWNER*c=p;uint32_t r;
 while(!cp_ce_owner_stopped(c)){r=WaitForSingleObject(c->gate,20);if(r==0)break;if(r!=258){c->error=CP_OWNER_IO;InterlockedExchange(&c->stop,1);}}
 if(!cp_ce_owner_stopped(c))c->worker_result=c->run(c,c->user);
 InterlockedExchange(&c->worker_done,1);return 0;
}
static void owner_join(CP_CE_OWNER*c){
 uint32_t r;
 if(!c->worker){c->joined=1;return;}
 /* Returning while a worker still uses USB would let USBD free its handles.
  * Wait errors are diagnostic, never permission to unload/terminate it. */
 while((r=WaitForSingleObject(c->worker,100))!=0){if(r!=258)c->error=CP_OWNER_IO;Sleep(1);}
 c->joined=1;
}
static int owner_handle(void**handle){if(!*handle)return 1;if(!CloseHandle(*handle))return 0;*handle=0;return 1;}
static int owner_cookie_free(CP_CE_OWNER*c){if(!c->cookie)return 1;if(LocalFree(c->cookie))return 0;c->cookie=0;return 1;}
static int owner_unpin(CP_CE_OWNER*c){void*pin=c->pin;if(!pin)return 1;if(!FreeLibrary(pin))return 0;c->pin=0;return 1;}
static int owner_remove(CP_CE_OWNER*c,uint32_t epoch){uint32_t i;int clean=1;
 if(!c||c->magic!=OWNER_MAGIC)return 0;
 while(!owner_lock(c,0xffffffffu)){c->error=CP_OWNER_IO;Sleep(1);}
 if(c->epoch!=epoch||c->state!=CP_OWNER_ACTIVE){ReleaseMutex(c->mutex);return 0;}
 c->state=CP_OWNER_REMOVING;c->notifications++;InterlockedExchange(&c->stop,1);
 for(i=0;i<c->count;i++)cp_ceio_quiesce(c->io[i]);
 EventModify(c->gate,3);owner_join(c);
 for(i=0;i<c->count;i++)if(cp_ce_usbd_detach(c->io[i])!=CPIO_OK)clean=0;
 if(!owner_handle(&c->worker))clean=0;if(!owner_handle(&c->gate))clean=0;if(!owner_cookie_free(c))clean=0;
 if(clean){c->device=0;c->state=CP_OWNER_CLOSED;}else{c->error=CP_OWNER_RETAINED;c->state=CP_OWNER_HELD;}
 /* done sees joined/retired state, with the self pin still held. */
 if(c->done)c->done(c,c->user);
 if(clean&&!owner_unpin(c)){c->state=CP_OWNER_HELD;c->error=CP_OWNER_RETAINED;}
 ReleaseMutex(c->mutex);return 1;
}
static int owner_notify(void*p,uint32_t code,void*a,void*b,void*d,void*e){OWNER_COOKIE*cookie=p;(void)a;(void)b;(void)d;(void)e;
 if(code!=1||!cookie)return 0;return owner_remove(cookie->owner,cookie->epoch);
}
uint32_t cp_ce_owner_dispose(CP_CE_OWNER*c){
 if(!c||c->magic!=OWNER_MAGIC)return CP_OWNER_INVALID;
 if((c->state!=CP_OWNER_IDLE&&c->state!=CP_OWNER_CLOSED)||c->worker||c->gate||c->pin||c->cookie||c->device)return CP_OWNER_BUSY;
 if(!owner_handle(&c->mutex))return CP_OWNER_IO;c->magic=0;c->state=CP_OWNER_IDLE;return CP_OWNER_OK;
}
uint32_t cp_ce_owner_request_stop(CP_CE_OWNER*c,uint32_t epoch){uint32_t i;
 if(!c||c->magic!=OWNER_MAGIC||!epoch)return CP_OWNER_INVALID;if(!owner_lock(c,0))return CP_OWNER_BUSY;
 if(c->epoch!=epoch||c->state!=CP_OWNER_ACTIVE){ReleaseMutex(c->mutex);return CP_OWNER_INVALID;}
 InterlockedExchange(&c->stop,1);for(i=0;i<c->count;i++)cp_ceio_cancel(c->io[i]);EventModify(c->gate,3);ReleaseMutex(c->mutex);return CP_OWNER_OK;
}
uint32_t cp_ce_owner_start(CP_CE_OWNER*c,void*device,const CP_CE_FUNCS*api,void*module,uint32_t epoch,CP_CE_IO*const*channels,uint32_t count,CP_CE_OWNER_RUN run,CP_CE_OWNER_DONE done,void*user){
 uint32_t i,j,n;uint16_t path[260];OWNER_COOKIE*cookie;int clean=1;
 if(!c||!device||!api||api->bytes<172||!module||!epoch||!channels||!count||count>CP_OWNER_CHANNELS||!run||!cp_ce_usbd_early(api))return CP_OWNER_INVALID;
 for(i=0;i<count;i++){
  CP_CE_IO*io=channels[i];if(!io||!owner_separate(c,sizeof *c,io,sizeof *io)||io->magic!=0x4f494341||io->device!=device||io->epoch!=epoch||!io->opened||io->pending||io->retained||io->busy||io->cancelled||!cp_ce_usbd_early(&io->api))return CP_OWNER_INVALID;
  for(j=0;j<i;j++)if(!owner_separate(channels[j],sizeof *io,io,sizeof *io))return CP_OWNER_INVALID;
 }
 if(InterlockedCompareExchange(&c->initializing,1,0))return CP_OWNER_BUSY;
 if(c->magic&&c->magic!=OWNER_MAGIC){InterlockedExchange(&c->initializing,0);return CP_OWNER_INVALID;}
 if(!c->magic){c->mutex=CreateMutexW(0,0,0);if(!c->mutex){InterlockedExchange(&c->initializing,0);return CP_OWNER_IO;}c->magic=OWNER_MAGIC;}
 InterlockedExchange(&c->initializing,0);
 if(!owner_lock(c,0))return CP_OWNER_BUSY;
 if((c->state!=CP_OWNER_IDLE&&c->state!=CP_OWNER_CLOSED)||epoch<=c->epoch){ReleaseMutex(c->mutex);return CP_OWNER_BUSY;}
 c->epoch=epoch;c->device=device;c->count=count;c->run=run;c->done=done;c->user=user;c->error=c->worker_result=c->notifications=c->joined=0;
 for(i=0;i<count;i++)c->io[i]=channels[i];for(i=0;i<sizeof c->api;i++)((uint8_t*)&c->api)[i]=((const uint8_t*)api)[i];
 InterlockedExchange(&c->stop,0);InterlockedExchange(&c->worker_done,0);
 n=GetModuleFileNameW(module,path,260);if(!n||n>=260)goto failed;c->pin=LoadLibraryW(path);if(!c->pin)goto failed;
 c->gate=CreateEventW(0,1,0,0);if(!c->gate)goto failed;c->cookie=LocalAlloc(0,sizeof(OWNER_COOKIE));if(!c->cookie)goto failed;
 cookie=c->cookie;cookie->owner=c;cookie->epoch=epoch;
 c->worker=CreateThread(0,0,owner_worker,c,0,0);if(!c->worker)goto failed;
 if(!c->api.fn[2]||!((int(*)(void*,void*,void*))c->api.fn[2])(device,(void*)owner_notify,cookie))goto failed;
 c->state=CP_OWNER_ACTIVE;
 if(!EventModify(c->gate,3)){c->error=CP_OWNER_IO;InterlockedExchange(&c->stop,1);}
 ReleaseMutex(c->mutex);return CP_OWNER_OK;
failed:
 c->error=CP_OWNER_IO;InterlockedExchange(&c->stop,1);if(c->gate)EventModify(c->gate,3);owner_join(c);
 for(i=0;i<count;i++)if(cp_ceio_close(c->io[i])!=CPIO_OK)clean=0;
 if(!owner_handle(&c->worker))clean=0;if(!owner_handle(&c->gate))clean=0;if(!owner_cookie_free(c))clean=0;
 if(clean){c->device=0;c->state=CP_OWNER_CLOSED;if(!owner_unpin(c))clean=0;}
 if(!clean){c->state=CP_OWNER_HELD;c->error=CP_OWNER_RETAINED;}
 ReleaseMutex(c->mutex);return clean?CP_OWNER_IO:CP_OWNER_RETAINED;
}
