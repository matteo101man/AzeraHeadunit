/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-service-worker.h"
extern void*CreateThread(void*,uint32_t,uint32_t(*)(void*),void*,uint32_t,uint32_t*);
extern int GetExitCodeThread(void*,uint32_t*);extern uint32_t GetTickCount(void);extern void Sleep(uint32_t);
static void csw_release(CP_CE_SERVICE_BUS*b){while(cp_ce_service_leave(b))Sleep(20);}
static uint32_t csw_run(void*user){CP_CE_SERVICE_WORKER*c=user;uint32_t r,active=0;
 r=cp_ce_service_claim(&c->bus,c->session,GetTickCount());if(r){c->result=r;goto cleanup;}
 while((r=cp_ce_service_enter(&c->bus,GetTickCount()))==CP_APP_BUSY)Sleep(20);if(r){c->result=r;goto cleanup;}
 r=cp_ce_app_open(&c->publisher,&c->bus.shared->policy,GetTickCount());
 if(!r)r=cp_service_ready(c->bus.shared,c->ready,c->trusted,GetTickCount());
 if(!r)r=cp_ce_app_poll(&c->publisher,&c->bus.shared->policy,GetTickCount());csw_release(&c->bus);if(r){c->result=r;goto cleanup;}c->started=1;
 for(;;){r=cp_ce_service_enter(&c->bus,GetTickCount());if(r==CP_APP_BUSY){Sleep(20);continue;}if(r){c->result=r;break;}
  r=cp_service_tick(c->bus.shared,GetTickCount());if(!r&&c->stop)cp_service_stop(c->bus.shared,GetTickCount());active=c->bus.shared->backend_epoch;
  /* Policy command rejection is an acknowledgement, never a transport fault. */
  if(!r)cp_ce_app_poll(&c->publisher,&c->bus.shared->policy,GetTickCount());csw_release(&c->bus);if(r){c->result=r;break;}if(c->stop&&!active)break;Sleep(20);
 }
cleanup:
 csw_release(&c->bus);
 /* Close the public plane before disposing private authority. No USB/backend
  * work under either lock, and no inverse public -> private acquisition. */
 while(cp_ce_app_close(&c->publisher))Sleep(20);
 if(c->bus.owner){
  for(;;){r=cp_ce_service_enter(&c->bus,GetTickCount());if(r==CP_APP_BUSY){Sleep(20);continue;}if(r)break;
   cp_service_tick(c->bus.shared,GetTickCount());r=cp_service_stop(c->bus.shared,GetTickCount());if(!r)r=cp_service_dispose(c->bus.shared);csw_release(&c->bus);if(!r)break;Sleep(20);
  }
 }
 while(cp_ce_service_close(&c->bus))Sleep(20);c->finished=1;return c->result;
}
uint32_t cp_ce_service_worker_start(CP_CE_SERVICE_WORKER*c,uint32_t session,uint32_t ready,uint32_t trusted){if(!c||!session||ready>1||trusted>8||c->thread||c->bus.mapping||c->bus.mutex||c->bus.shared||c->publisher.mapping||c->publisher.mutex||c->publisher.shared)return CP_APP_INVALID;
 c->stop=c->started=c->finished=c->result=0;c->session=session;c->ready=ready;c->trusted=trusted;c->thread=CreateThread(0,0,csw_run,c,0,0);return c->thread?0:CP_APP_NOT_READY;
}
void cp_ce_service_worker_stop(CP_CE_SERVICE_WORKER*c){if(c)c->stop=1;}
uint32_t cp_ce_service_worker_join(CP_CE_SERVICE_WORKER*c,uint32_t*result){uint32_t code=259;if(!c||!result||!c->thread)return CP_APP_INVALID;if(!GetExitCodeThread(c->thread,&code)||code==259||WaitForSingleObject(c->thread,0)!=0||!c->finished)return CP_APP_BUSY;if(!CloseHandle(c->thread))return CP_APP_BUSY;c->thread=0;*result=c->result;return 0;}
