static CP_CE_SERVICE_WORKER resident;static U32 resident_info[16]={0x53555a41,1};
static void resident_unlock(CP_CE_SERVICE_BUS*b){while(cp_ce_service_leave(b))Sleep(20);}
static int resident_snapshot(int before){CP_CE_SERVICE_BUS b={0};U32 start=GetTickCount(),r;int ok=0;
 while(GetTickCount()-start<3000){r=cp_ce_service_join(&b,GetTickCount());if(!r){r=cp_ce_service_enter(&b,GetTickCount());if(!r){CP_SERVICE_STATE*s=b.shared;
  if(before){resident_info[12]=s->policy.window_until;ok=s->policy.session==72&&!s->backend_epoch&&s->ready&&s->policy.window_until&&!s->policy.attempts;resident_info[3]=ok;}
  else{resident_info[7]=s->policy.session;resident_info[8]=s->policy.attempts;resident_info[9]=s->last_epoch;resident_info[10]=s->backend_epoch;resident_info[11]=s->policy.trusted;ok=s->policy.session==72&&s->policy.attempts==1&&s->last_epoch==3&&!s->backend_epoch&&s->policy.trusted==1&&s->ready;resident_info[4]=ok;}
  resident_unlock(&b);
 }}resident_unlock(&b);while(cp_ce_service_close(&b))Sleep(20);if(ok)return 1;Sleep(20);}return 0;
}
static int resident_start(void){U32 start=GetTickCount();if(cp_ce_service_worker_start(&resident,72,1,0))return 0;while(!resident.started&&GetTickCount()-start<5000)Sleep(20);resident_info[2]=resident.started!=0;return resident_info[2];}
static int resident_end(void){U32 start=GetTickCount(),result=99;int ok=1;if(resident.thread){if(!resident_snapshot(0))ok=0;cp_ce_service_worker_stop(&resident);while(cp_ce_service_worker_join(&resident,&result)==CP_APP_BUSY&&GetTickCount()-start<15000)Sleep(20);if(resident.thread||result||resident.bus.mapping||resident.bus.shared||resident.bus.mutex||resident.publisher.mapping||resident.publisher.mutex||resident.publisher.shared)ok=0;resident_info[5]=ok;if(ui_controller&&ui_wait(241,0,5000))resident_info[6]=1;else ok=0;}return ok;}
