#include "ce-screen-control.h"
CP_SCREEN_RESOURCE resource;CP_BP_VIEW resource_parser;uint32_t mode_meta[12];
CP_SCREEN_CONTROL_OWNER screen_owner;CP_SCREEN_CONTROL_SHARED screen_shared;CP_SCREEN_CONTROL_WORK screen_work;CP_CE_SCREEN_CONTROL screen_bridge,second_bridge;
uint32_t sc_session=901,sc_sequence=1,sc_operation=1,sc_result,sc_epoch,sc_cseq,sc_status=200;
uint32_t wait_result,release_fail,release_fail_at,releases,unmap_fail,close_fail,create_fail,held,waits,backend_locked;
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;return create_fail==1?0:(void*)100;}
void*CreateFileMappingW(void*a,void*b,uint32_t c,uint32_t d,uint32_t e,const uint16_t*f){(void)a;(void)b;(void)c;(void)d;(void)f;return create_fail==2||e!=128?0:(void*)101;}
void*MapViewOfFile(void*a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){(void)a;(void)b;(void)c;(void)d;(void)e;return create_fail==3?0:&screen_shared;}
int UnmapViewOfFile(void*p){(void)p;return !unmap_fail;}
uint32_t WaitForSingleObject(void*h,uint32_t ms){(void)h;if(ms)return 0xffffffffu;waits++;if(wait_result==0||wait_result==0x80)held++;return wait_result;}
int ReleaseMutex(void*h){(void)h;releases++;if(release_fail||(release_fail_at&&releases>=release_fail_at))return 0;if(held)held--;return 1;}
int CloseHandle(void*h){return close_fail!=(uint32_t)(uintptr_t)h&&!held;}
/* @SERVICE_FIXTURE@ */
uint32_t Mode(uint32_t op){switch(op){
 case 0:return cp_screen_resource_begin(&resource,&service);
 case 1:return cp_screen_resource_allowed(&resource);
 case 2:cp_screen_resource_stop(&resource);cp_bpv_stop(&resource_parser);return 0;
 case 3:mode_meta[7]=1;return 0;
 case 20:return cp_screen_control_begin(&screen_owner,&resource,sc_session);
 case 21:return cp_screen_control_publish(&screen_owner,&screen_shared,now);
 case 22:return cp_screen_control_submit(&screen_shared,screen_shared.session,screen_shared.epoch,screen_shared.generation,sc_sequence,sc_operation,now);
 case 23:return cp_screen_control_take(&screen_owner,&screen_shared,&screen_work,now);
 case 24:sc_result=cp_screen_control_apply(&screen_owner,&screen_work,now);return sc_result;
 case 25:return cp_screen_control_ack(&screen_owner,&screen_shared,&screen_work,sc_result,now);
 case 26:return cp_screen_control_refresh(&screen_owner);
 case 27:return cp_screen_control_valid(&screen_shared,now);
 case 28:return cp_screen_control_response(&screen_owner,sc_epoch,sc_cseq,sc_status);
 case 29:cp_screen_control_stop(&screen_owner);cp_crypto_wipe(&screen_shared,sizeof screen_shared);cp_crypto_wipe(&screen_work,sizeof screen_work);cp_crypto_wipe(&screen_bridge,sizeof screen_bridge);cp_crypto_wipe(&second_bridge,sizeof second_bridge);wait_result=release_fail=release_fail_at=releases=unmap_fail=close_fail=create_fail=held=waits=backend_locked=0;sc_session=901;sc_sequence=sc_operation=1;sc_status=200;return 0;
 case 30:return cp_ce_screen_control_open(&screen_bridge,&screen_owner,now);
 case 31:return cp_ce_screen_control_poll(&screen_bridge,&screen_owner,now);
 case 32:return cp_ce_screen_control_close(&screen_bridge);
 case 33:return cp_ce_screen_control_open(&second_bridge,&screen_owner,now);
 case 34:return cp_ce_screen_control_close(&second_bridge);
 case 35:return sizeof(screen_bridge);
 case 36:return cp_ce_screen_control_beat(&screen_bridge,&screen_owner,now);
 case 37:return cp_screen_permanent(&resource,sc_operation,now,&sc_cseq);
 case 38:return cp_screen_permanent(0,sc_operation,now,&sc_cseq);
 case 39:return cp_screen_permanent(&resource,sc_operation,now,0);
 }return 99;}
