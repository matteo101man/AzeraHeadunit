#include "app-control.c"
#include "service-state.c"
#include "ce-service-bus.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
extern U32 GetTickCount(void);extern void Sleep(U32);extern U32 GetFileAttributesW(const W*);extern void ExitThread(U32);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);
static CP_CE_SERVICE_BUS client;static U32 info[16]={0x43425a41,1};
void CollectorEntry(void){U32 r,start,deadline=0,n=0,attached=0;H f;
 if(cp_ce_service_join(&client,GetTickCount()))goto finish;info[2]=1;
 if(cp_ce_service_enter(&client,GetTickCount()))goto finish;deadline=client.shared->policy.window_until;info[3]=deadline!=0;
 r=cp_service_attach(client.shared,client.session,1,GetTickCount());attached=!r;info[4]=!r&&client.shared->policy.window_until==deadline;
 info[5]=cp_service_enroll(client.shared,client.session,1,GetTickCount())==0;info[6]=cp_service_enroll(client.shared,client.session,1,GetTickCount())==CP_APP_NOT_READY;
 info[7]=cp_service_update(client.shared,client.session,1,CP_APP_VERIFIED,1,0,1,GetTickCount())==0;while(cp_ce_service_leave(&client))Sleep(20);
 start=GetTickCount();while(GetTickCount()-start<12000&&GetFileAttributesW(L("\\DiskB\\service-backend-release.bin"))==0xffffffffu){if(!cp_ce_service_enter(&client,GetTickCount())){cp_service_update(client.shared,client.session,1,CP_APP_VERIFIED,1,0,1,GetTickCount());while(cp_ce_service_leave(&client))Sleep(20);}Sleep(20);}
finish:
 while(cp_ce_service_leave(&client))Sleep(20);
 if(attached){while((r=cp_ce_service_enter(&client,GetTickCount()))==CP_APP_BUSY)Sleep(20);if(!r){info[8]=cp_service_detach(client.shared,client.session,1,GetTickCount())==0;while(cp_ce_service_leave(&client))Sleep(20);}}
 while(cp_ce_service_close(&client))Sleep(20);info[9]=!client.shared&&!client.mapping&&!client.mutex;
 f=CreateFileW(L("\\DiskB\\service-child-info.bin"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,info,sizeof info,&n,0);FlushFileBuffers(f);CloseHandle(f);}r=0;for(n=2;n<10;n++)if(!info[n])r=1;ExitThread(r);
}
