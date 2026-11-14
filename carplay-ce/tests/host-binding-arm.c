#define Run ConfigRun
#include "host-config-arm.c"
#undef Run
#include "host-binding.h"
CP_HOST_DESCRIPTOR descriptor;CP_CE_HOST_BINDING publisher,borrower;CP_HOST_CONFIG copied;
uint32_t wait_result,release_fail,unmap_fail,handle_fail,gate_held,session=71;
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;return (void*)101;}
void*CreateFileMappingW(void*a,void*b,uint32_t c,uint32_t d,uint32_t e,const uint16_t*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return (void*)102;}
void*MapViewOfFile(void*a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){(void)a;(void)b;(void)c;(void)d;(void)e;return &descriptor;}
uint32_t WaitForSingleObject(void*a,uint32_t b){(void)a;(void)b;if(wait_result==0||wait_result==128)gate_held++;return wait_result;}
int ReleaseMutex(void*a){(void)a;if(release_fail)return 0;if(gate_held)gate_held--;return 1;}
int UnmapViewOfFile(void*a){(void)a;return !unmap_fail;}int CloseHandle(void*a){(void)a;return !handle_fail;}
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 0:for(i=0;i<sizeof descriptor;i++)((uint8_t*)&descriptor)[i]=0;for(i=0;i<sizeof publisher;i++)((uint8_t*)&publisher)[i]=((uint8_t*)&borrower)[i]=0;wait_result=release_fail=unmap_fail=handle_fail=gate_held=0;session=71;return ConfigRun(0);
 case 1:return cp_ce_host_binding_publish(&publisher,session,&config);
 case 2:return cp_ce_host_binding_read(&borrower,session,&copied);
 case 3:return cp_ce_host_binding_close(&publisher);
 case 4:return cp_ce_host_binding_close(&borrower);
 case 5:return sizeof descriptor;
 case 6:return sizeof publisher;
 }return 99;}
