#include "ce-app-control.h"
CP_APP_CONTROL policy,other_policy;CP_APP_SHARED shared;CP_CE_APP_CONTROL publisher,other_publisher;
uint32_t session=71,revision=2,sequence=1,operation=1,argument,now=1000,state=1,trusted,epoch=1,error,busy,capable=1;
uint32_t wait_result,release_fail,unmap_fail,close_fail,create_fail,waits,releases,held,unmaps,closes;
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;return create_fail==1?0:(void*)100;}
void*CreateFileMappingW(void*a,void*b,uint32_t c,uint32_t d,uint32_t e,const uint16_t*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return create_fail==2?0:(void*)101;}
void*MapViewOfFile(void*a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){(void)a;(void)b;(void)c;(void)d;(void)e;return create_fail==3?0:&shared;}
int UnmapViewOfFile(void*p){(void)p;unmaps++;return !unmap_fail;}
uint32_t WaitForSingleObject(void*h,uint32_t ms){(void)h;if(ms)return 0xffffffffu;waits++;if(wait_result==0||wait_result==0x80)held++;return wait_result;}
int ReleaseMutex(void*h){(void)h;releases++;if(release_fail)return 0;if(held)held--;return 1;}
int CloseHandle(void*h){closes++;if(close_fail==(uint32_t)(uintptr_t)h||((uint32_t)(uintptr_t)h==100&&held))return 0;return 1;}
uint32_t GetLastError(void){return 5;}
uint32_t Run(uint32_t op){switch(op){
 case 0:return cp_app_begin(&policy,session,now);
 case 1:return cp_app_request(&policy,session,revision,sequence,operation,argument,now);
 case 2:return cp_app_take_enrollment(&policy,now);
 case 3:cp_app_tick(&policy,now);return 0;
 case 4:cp_app_publish(&policy,&shared,now);return 0;
 case 5:return cp_app_poll(&policy,&shared,now);
 case 6:return cp_app_submit(&shared,session,revision,sequence,operation,now);
 case 7:return sizeof(shared);
 case 8:cp_app_stop(&policy);return 0;
 case 9:cp_app_update(&policy,state,trusted,epoch,error,busy,capable);return 0;
 case 10:return cp_ce_app_open(&publisher,&policy,now);
 case 11:return cp_ce_app_poll(&publisher,&policy,now);
 case 12:return cp_ce_app_close(&publisher);
 case 13:return cp_app_snapshot_valid(&shared,now);
 case 14:cp_app_begin(&other_policy,72,now);return cp_ce_app_open(&other_publisher,&other_policy,now);
 case 15:return cp_ce_app_close(&other_publisher);
 case 16:return cp_app_rebind(&policy,session,now);
 }return 99;}
