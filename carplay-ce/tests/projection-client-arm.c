#include "projection-input.c"
#include "ce-projection-client.c"
CP_CE_PROJECTION_CLIENT client;CP_PROJECTION_INPUT_SHARED mapping;
uint32_t now=1000,token=77,lock_result,release_ok=1,unmap_ok=1,close_ok=1,create_ok=1,map_ok=1;
uint32_t locks,releases,unmaps,closes,opens,message=0x201,lparam=100|(40<<16),meta[24];
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;opens++;return create_ok?(void*)1:0;}
uint32_t WaitForSingleObject(void*h,uint32_t ms){(void)h;if(ms)return 0xffffffffu;locks++;return lock_result;}
int ReleaseMutex(void*h){(void)h;releases++;return release_ok;}
void*CreateFileMappingW(void*a,void*b,uint32_t c,uint32_t d,uint32_t e,const uint16_t*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;opens++;return create_ok?(void*)2:0;}
void*MapViewOfFile(void*a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){(void)a;(void)b;(void)c;(void)d;(void)e;return map_ok?&mapping:0;}
int UnmapViewOfFile(void*p){(void)p;unmaps++;return unmap_ok;}
int CloseHandle(void*p){(void)p;closes++;return close_ok;}
uint32_t Run(uint32_t op){uint32_t i;switch(op){
case 0:for(i=0;i<sizeof client;i++)((uint8_t*)&client)[i]=0;for(i=0;i<sizeof mapping;i++)((uint8_t*)&mapping)[i]=0;mapping.magic=CP_PROJECTION_INPUT_MAGIC;mapping.version=1;mapping.bytes=sizeof mapping;mapping.session=900;mapping.epoch=71;mapping.revision=1;mapping.heartbeat=now=1000;mapping.ready=1;mapping.width=800;mapping.height=480;mapping.view_width=800;mapping.view_height=480;lock_result=0;release_ok=unmap_ok=close_ok=create_ok=map_ok=1;locks=releases=unmaps=closes=opens=0;return 0;
case 1:return cp_ce_projection_open(&client,token,now);
case 2:return cp_ce_projection_message(&client,message,0,lparam,now);
case 3:return cp_ce_projection_refresh(&client,now);
case 4:return cp_ce_projection_close(&client,now);
case 5:meta[0]=client.active;meta[1]=client.closing;meta[2]=client.locked;meta[3]=client.cancel_pending;meta[4]=client.abandoned;meta[5]=client.view!=0;meta[6]=client.mutex!=0;meta[7]=client.mapping!=0;meta[8]=client.submitted;meta[9]=client.cancellations;meta[10]=mapping.client;meta[11]=mapping.write;meta[12]=mapping.read;meta[13]=mapping.cancel_serial;meta[14]=mapping.client_heartbeat;meta[15]=unmaps;meta[16]=closes;meta[17]=sizeof client;meta[18]=locks;meta[19]=releases;return 0;
}return 99;}
