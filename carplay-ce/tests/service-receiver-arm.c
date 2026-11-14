#define ENROLL_ENTRY EnrollmentBaseRun
#include "enrollment-channel-arm.c"
#undef ENROLL_ENTRY
#include "service-receiver.h"
CP_SERVICE_STATE resident;CP_SERVICE_BACKEND backend;CP_SERVICE_CHANNEL binding;uint32_t server_alive=1,service_sequence=1,service_meta[16],gate_wait,gate_held;
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;return (void*)100;}
void*CreateFileMappingW(void*a,void*b,uint32_t c,uint32_t d,uint32_t e,const uint16_t*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return (void*)101;}
void*MapViewOfFile(void*a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){(void)a;(void)b;(void)c;(void)d;(void)e;return &resident;}
uint32_t WaitForSingleObject(void*a,uint32_t b){(void)a;(void)b;if(!gate_wait)gate_held++;return gate_wait;}
int ReleaseMutex(void*a){(void)a;if(gate_held)gate_held--;return 1;}int UnmapViewOfFile(void*a){(void)a;return 1;}int CloseHandle(void*a){(void)a;return 1;}
void Sleep(uint32_t n){now+=n;}
static uint32_t bind(void){static const uint8_t code[]="3939";CP_SETUP_CONFIG cfg={&store.identity,code,4,setup_random,save_phone,&store};return cp_service_channel_bind(&binding,&backend,&connection.protocol,&cfg);}
uint32_t Run(uint32_t op){uint32_t r;if(op==2){r=EnrollmentBaseRun(op);cp_service_channel_stop(&binding);cp_service_backend_retire(&backend,now);cp_crypto_wipe(&resident,sizeof resident);server_alive=1;service_sequence=1;gate_wait=0;return r;}
 if(op==1){if(server_alive)cp_service_tick(&resident,now);r=EnrollmentBaseRun(op);if(binding.active)cp_service_channel_sync(&binding,store.count,now);return r;}
 switch(op){
 case 40:r=cp_service_begin(&resident,91,1,store.count,now);if(r)return r;return cp_service_backend_open(&backend,epoch,store.count,now);
 case 41:return cp_app_request(&resident.policy,91,resident.policy.revision,service_sequence++,CP_APP_OPEN,0,now);
 case 42:return bind();
 case 43:return cp_service_channel_stop(&binding);
 case 44:service_meta[0]=resident.policy.state;service_meta[1]=resident.policy.window_until;service_meta[2]=resident.policy.attempts;service_meta[3]=resident.policy.busy;service_meta[4]=resident.policy.capable;service_meta[5]=resident.policy.trusted;service_meta[6]=resident.backend_epoch;service_meta[7]=backend.active;service_meta[8]=backend.channels;service_meta[9]=setup_random_calls;service_meta[10]=save_calls;service_meta[11]=sizeof backend;service_meta[12]=sizeof binding;service_meta[13]=gate_held;service_meta[14]=resident.heartbeat;service_meta[15]=resident.backend_heartbeat;return 0;
 case 45:return cp_service_stop(&resident,now);
 case 46:server_alive=0;return 0;
 case 47:return cp_service_backend_retire(&backend,now);
 case 48:return cp_service_backend_touch(&backend,now);
 case 49:resident.policy.session=92;return 0;
 case 50:cp_channel_ip6_stop(&connection);return 0;
 case 52:r=cp_service_begin(&resident,91,1,store.count,now);if(r)return r;return cp_ce_service_join(&backend.bus,now);
 case 53:return cp_service_backend_activate(&backend,epoch,store.count,now);
 case 51:return cp_service_backend_open(&backend,epoch,store.count,now);
 }
 return EnrollmentBaseRun(op);
}
