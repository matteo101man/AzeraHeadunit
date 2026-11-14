/* Private fixture orchestration. The service itself is the shipping executable.
 * Only this test seeds a deterministic empty accessory identity and config. */
#include "host-config.h"
static U32 resident_info[16]={0x53555a41,1},host_process[4],host_config_owned;static uint8_t host_seed[1280];
static void resident_unlock(CP_CE_SERVICE_BUS*b){while(cp_ce_service_leave(b))Sleep(20);}
static int host_join(U32*pi,U32 expected){U32 code=259;int ok=WaitForSingleObject((H)pi[0],15000)==0&&GetExitCodeProcess((H)pi[0],&code)&&code==expected;if(!CloseHandle((H)pi[0]))ok=0;if(!CloseHandle((H)pi[1]))ok=0;pi[0]=pi[1]=0;return ok;}
static int resident_snapshot(int before){CP_CE_SERVICE_BUS b={0};U32 start=GetTickCount(),r;int ok=0;
 while(GetTickCount()-start<6000){r=cp_ce_service_join(&b,GetTickCount());if(!r){r=cp_ce_service_enter(&b,GetTickCount());if(!r){CP_SERVICE_STATE*s=b.shared;
  if(before){resident_info[12]=s->policy.window_until;ok=s->policy.session==resident_session&&!s->backend_epoch&&s->ready&&s->policy.window_until&&!s->policy.attempts;resident_info[3]=ok;}
  else{resident_info[7]=s->policy.session;resident_info[8]=s->policy.attempts;resident_info[9]=s->last_epoch;resident_info[10]=s->backend_epoch;resident_info[11]=s->policy.trusted;ok=s->policy.session==resident_session&&s->policy.attempts==1&&s->last_epoch==3&&!s->backend_epoch&&s->policy.trusted==1&&s->ready;resident_info[4]=ok;}
  resident_unlock(&b);
 }}resident_unlock(&b);while(cp_ce_service_close(&b))Sleep(20);if(ok)return 1;Sleep(20);}return 0;
}
static int resident_start(void){H mutex=0,key=0;CP_CE_SERVICE_BUS b={0};U32 disposition,one=1,flags=3,start,r,n=0;const W*dir=L("\\DiskB\\private-identity");int ok=0;
 mutex=CreateMutexW(0,0,CP_HOST_MUTEX);if(!mutex||WaitForSingleObject(mutex,0)!=0)goto done;
 if(RegOpenKeyExW((H)0x80000002u,CP_HOST_KEY,0,0,&key)!=2)goto unlock;
 if(!read(L("\\DiskB\\enrollment-a.expected"),(U32*)host_seed,1280)||!write(L("\\DiskB\\private-identity\\carplay-a.db"),host_seed,1280))goto unlock;
 if(RegCreateKeyExW((H)0x80000002u,CP_HOST_KEY,0,0,0,0,0,&key,&disposition))goto unlock;host_config_owned=1;while(dir[n])n++;
 ok=!RegSetValueExW(key,L("Version"),0,4,&one,4)&&!RegSetValueExW(key,L("Enabled"),0,4,&one,4)&&!RegSetValueExW(key,L("BackendFlags"),0,4,&flags,4)&&!RegSetValueExW(key,L("StoreDirectory"),0,1,dir,(n+1)*2)&&!RegFlushKey(key);
unlock:if(key){if(RegCloseKey(key))ok=0;key=0;}if(!ReleaseMutex(mutex))ok=0;
done:if(mutex&&!CloseHandle(mutex))ok=0;for(n=0;n<1280;n++)host_seed[n]=0;if(!ok)return 0;
 if(!CreateProcessW(L("\\DiskB\\AzeraCarPlayService.exe"),0,0,0,0,0,0,0,0,host_process))return 0;
 ok=0;start=GetTickCount();while(GetTickCount()-start<14000){r=cp_ce_service_join(&b,GetTickCount());if(!r){r=cp_ce_service_enter(&b,GetTickCount());if(!r){ok=b.shared->ready&&!b.shared->policy.trusted&&!b.shared->backend_epoch;resident_session=b.session;resident_unlock(&b);}}while(cp_ce_service_close(&b))Sleep(20);if(ok){resident_info[2]=1;return 1;}Sleep(20);}return 0;
}
static int resident_end(void){U32 pi[4]={0};int ok=1;if(host_process[0]){if(!resident_snapshot(0))ok=0;
 if(!CreateProcessW(L("\\DiskB\\AzeraCarPlayStop.exe"),0,0,0,0,0,0,0,0,pi))ok=0;else if(!host_join(pi,0))ok=0;
 if(!host_join(host_process,0))ok=0;resident_info[5]=ok;if(ui_controller&&ui_wait(241,0,5000))resident_info[6]=1;else ok=0;}
 if(host_config_owned){if(RegDeleteKeyW((H)0x80000002u,CP_HOST_KEY))ok=0;else resident_info[13]=1;host_config_owned=0;}return ok;
}
