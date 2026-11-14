/* SPDX-License-Identifier: GPL-3.0-or-later
 * Standalone resident process. No identity provisioning or USB registration. */
#include "host-config.c"
#include "host-binding.c"
#include "app-control.c"
#include "service-state.c"
#include "ce-service-bus.c"
#include "ce-app-control.c"
#include "ce-service-worker.c"
#include "pair-store.c"
#include "ce-pair-store.c"
extern void*CreateEventW(void*,int,int,const uint16_t*);extern int EventModify(void*,uint32_t);
extern uint32_t GetFileAttributesW(const uint16_t*);extern void OutputDebugStringW(const uint16_t*);extern void ExitThread(uint32_t);
static CP_CE_HOST_BINDING binding;static CP_CE_SERVICE_WORKER worker;static CP_PAIR_STORE store;static CP_CE_PAIR_STORE files;static CP_HOST_CONFIG config;static CP_HOST_CONFIG_READER reader;
static void host_close(void**p){while(*p){if(CloseHandle(*p))*p=0;else Sleep(20);}}
void CollectorEntry(void){void*mutex=0,*stop=0,*started=0;uint32_t lock=0,r,result=0,ready=0,trusted=0,session=0,at,tries;
 mutex=CreateMutexW(0,0,CP_HOST_MUTEX);if(!mutex){result=CP_APP_NOT_READY;goto finish;}r=WaitForSingleObject(mutex,0);if(r==0||r==0x80)lock=1;if(r!=0){result=CP_APP_BUSY;goto finish;}
 stop=CreateEventW(0,1,0,CP_HOST_STOP);started=CreateEventW(0,1,0,CP_HOST_STARTED);if(!stop||!started||!EventModify(stop,2)||!EventModify(started,2)){result=CP_APP_NOT_READY;goto finish;}
 r=cp_ce_host_config_read(&reader,&config);while(cp_ce_host_config_close(&reader))Sleep(20);
 if(!r&&config.enabled){r=GetFileAttributesW(config.store_directory);if(r!=0xffffffffu&&(r&0x10)&&!cp_ce_store_init(&files,config.store_directory)&&!cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&files)){ready=1;trusted=store.count;}}
 cp_store_stop(&store);while(cp_ce_store_close(&files))Sleep(20);cp_crypto_wipe(&files,sizeof files);if(!ready)cp_crypto_wipe(&config,sizeof config);
 if(!ready)OutputDebugStringW((const uint16_t*)L"AZERA CARPLAY HOST: receiver disabled or configuration/store unavailable");
 at=GetTickCount();do{session=0;for(tries=0;tries<4&&!session;tries++)if(cp_ce_pair_random(0,(uint8_t*)&session,4)){result=CP_APP_NOT_READY;goto finish;}if(!session){result=CP_APP_NOT_READY;goto finish;}
  r=cp_ce_service_worker_start(&worker,session,ready,trusted);if(r){result=r;goto finish;}
  while(!worker.started&&!worker.finished)Sleep(20);if(worker.started&&!worker.finished)break;
  while(cp_ce_service_worker_join(&worker,&result)==CP_APP_BUSY)Sleep(20);if(result!=CP_APP_BUSY&&result!=CP_APP_STALE)goto finish;Sleep(100);
 }while(GetTickCount()-at<6000);
 if(!worker.started||worker.finished){result=CP_APP_BUSY;goto finish;}
 while((r=cp_ce_host_binding_publish(&binding,session,&config))==CP_APP_BUSY)Sleep(20);cp_crypto_wipe(&config,sizeof config);if(r){result=r;goto finish;}if(!EventModify(started,3)){result=CP_APP_NOT_READY;goto finish;}
 OutputDebugStringW((const uint16_t*)L"AZERA CARPLAY HOST: resident publisher started");
 while(WaitForSingleObject(stop,100)==0x102u&&!worker.finished){}while(cp_ce_host_binding_close(&binding))Sleep(20);cp_ce_service_worker_stop(&worker);
 while(cp_ce_service_worker_join(&worker,&result)==CP_APP_BUSY)Sleep(20);
finish:
 while(cp_ce_host_binding_close(&binding))Sleep(20);
 if(worker.thread){cp_ce_service_worker_stop(&worker);while(cp_ce_service_worker_join(&worker,&r)==CP_APP_BUSY)Sleep(20);if(!result)result=r;}
 while(cp_ce_host_config_close(&reader))Sleep(20);cp_store_stop(&store);while(cp_ce_store_close(&files))Sleep(20);cp_crypto_wipe(&files,sizeof files);cp_crypto_wipe(&config,sizeof config);
 if(started)EventModify(started,2);host_close(&started);host_close(&stop);if(lock){while(!ReleaseMutex(mutex))Sleep(20);lock=0;}host_close(&mutex);ExitThread(result);
}
