#include "ce-service-bus.h"
CP_SERVICE_STATE state;CP_CE_SERVICE_BUS bus,client;
uint32_t now=1000,session=71,epoch=1,sequence=1,ready=1,trusted,result_state=1,busy,error;
uint32_t wait_result,release_fail,unmap_fail,close_fail,create_fail,waits,releases,held,closes;
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;return create_fail==1?0:(void*)100;}
void*CreateFileMappingW(void*a,void*b,uint32_t c,uint32_t d,uint32_t e,const uint16_t*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return create_fail==2?0:(void*)101;}
void*MapViewOfFile(void*a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){(void)a;(void)b;(void)c;(void)d;(void)e;return create_fail==3?0:&state;}
uint32_t WaitForSingleObject(void*a,uint32_t b){(void)a;(void)b;waits++;if(wait_result==0||wait_result==0x80)held++;return wait_result;}
int ReleaseMutex(void*a){(void)a;releases++;if(release_fail)return 0;if(held)held--;return 1;}
int UnmapViewOfFile(void*a){(void)a;return !unmap_fail;}
int CloseHandle(void*a){(void)a;closes++;return !close_fail;}
uint32_t Run(uint32_t op){switch(op){
 case 0:return cp_service_begin(&state,session,ready,trusted,now);
 case 1:return cp_app_request(&state.policy,session,state.policy.revision,sequence,CP_APP_OPEN,0,now);
 case 2:return cp_service_attach(&state,session,epoch,now);
 case 3:return cp_service_enroll(&state,session,epoch,now);
 case 4:return cp_service_update(&state,session,epoch,result_state,trusted,error,busy,now);
 case 5:return cp_service_detach(&state,session,epoch,now);
 case 6:return cp_service_tick(&state,now);
 case 7:return cp_service_stop(&state,now);
 case 8:return cp_service_dispose(&state);
 case 9:return cp_service_valid(&state);
 case 10:return sizeof state;
 case 11:return cp_ce_service_claim(&bus,session,now);
 case 12:return cp_ce_service_join(&client,now);
 case 13:return cp_ce_service_enter(&bus,now);
 case 14:return cp_ce_service_enter(&client,now);
 case 15:return cp_ce_service_leave(&bus);
 case 16:return cp_ce_service_leave(&client);
 case 17:return cp_ce_service_close(&bus);
 case 18:return cp_ce_service_close(&client);
 case 19:return cp_service_ready(&state,ready,trusted,now);
 case 20:return cp_ce_service_claim(&client,session,now);
 case 21:return cp_ce_service_detach(&client,epoch,now);
 }return 99;}
