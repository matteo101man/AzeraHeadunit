/* Receiver process: named IPC and child lifetime; no UI report injection. */
extern CPNH CreateMutexW(void*,int,const CPNW*);
extern uint32_t WaitForSingleObject(CPNH,uint32_t);
extern int ReleaseMutex(CPNH);
extern CPNH CreateFileMappingW(CPNH,void*,uint32_t,uint32_t,uint32_t,const CPNW*);
extern void* MapViewOfFile(CPNH,uint32_t,uint32_t,uint32_t,uint32_t);
extern int UnmapViewOfFile(void*);
extern int CreateProcessW(const CPNW*,CPNW*,void*,void*,int,uint32_t,void*,const CPNW*,void*,void*);
extern int GetExitCodeProcess(CPNH,uint32_t*);
typedef int32_t (*CROSS_PROC)(CPNH,uint32_t,uint32_t,int32_t);
typedef struct {uint32_t style;CROSS_PROC proc;int32_t ce,we;CPNH instance,icon,cursor,brush;const CPNW*menu,*name;} CROSS_WC;
extern uint32_t GetWindowThreadProcessId(CPNH,uint32_t*);
extern CPNH GetModuleHandleW(const CPNW*);
extern uint16_t RegisterClassW(const CROSS_WC*);
extern CPNH CreateWindowExW(uint32_t,const CPNW*,const CPNW*,uint32_t,int32_t,int32_t,int32_t,int32_t,CPNH,CPNH,CPNH,void*);
extern int32_t DefWindowProcW(CPNH,uint32_t,uint32_t,int32_t);
extern int DestroyWindow(CPNH);
extern int UnregisterClassW(const CPNW*,CPNH);
static CPNH identity_window,identity_instance;
static int32_t identity_proc(CPNH h,uint32_t m,uint32_t w,int32_t l){return DefWindowProcW(h,m,w,l);}
static CP_PROJECTION_INPUT_OWNER projection;static CP_PROJECTION_INPUT_WORK work_item;
static CP_PROJECTION_INPUT_SHARED*receiver_view;static CPNH input_mutex,input_mapping,child[4];
static uint32_t cross_record[32]={0x43585a41,1},stage_sent,child_started;
#define native_touch projection.touch
static uint32_t input_lock(void){return WaitForSingleObject(input_mutex,0)==0;}
static uint32_t input_unlock(void){return ReleaseMutex(input_mutex)!=0;}
static uint32_t touch_start(CP_EVENT_SERVICE*s){CP_TOUCH_VIEWPORT v={100,40,600,360,800,480};uint32_t zero=0;CROSS_WC wc={0};if(cp_projection_input_owner_begin(&projection,s,&v,900,1))return 0;
 input_mutex=CreateMutexW(0,0,CP_PROJECTION_INPUT_LOCK);if(!input_mutex)return 0;input_mapping=CreateFileMappingW((CPNH)0xffffffffu,0,4,0,sizeof(*receiver_view),CP_PROJECTION_INPUT_MAP);if(!input_mapping)return 0;receiver_view=MapViewOfFile(input_mapping,2,0,0,sizeof(*receiver_view));if(!receiver_view)return 0;
 if(!input_lock())return 0;if(cp_projection_input_owner_publish(&projection,receiver_view,GetTickCount()))return 0;if(!input_unlock()||!write(NW("\\DiskB\\cross-input-stage.bin"),&zero,4))return 0;
 identity_instance=GetModuleHandleW(0);wc.proc=identity_proc;wc.instance=identity_instance;wc.name=NW("AzeraReceiverInputIdentity");if(!RegisterClassW(&wc))return 0;identity_window=CreateWindowExW(0,wc.name,NW("Receiver identity"),0,0,0,8,8,0,0,identity_instance,0);if(!identity_window)return 0;GetWindowThreadProcessId(identity_window,&cross_record[3]);if(!CreateProcessW(NW("\\DiskB\\AzeraProjectionInputUI.exe"),0,0,0,0,0,0,0,0,child))return 0;child_started=cross_record[2]=1;cross_record[4]=(uint32_t)(uintptr_t)child[2];cross_record[5]=cross_record[3]!=cross_record[4]&&cross_record[4]!=0;return cross_record[5];}
static uint32_t touch_tick(void){uint32_t r,ack,age=0,client=0,now=GetTickCount();if(!projection.active||!projection.touch.service||!projection.touch.service->active||!projection.touch.service->event||!projection.touch.service->event->active)return 1;if(!input_lock())return 1;r=cp_projection_input_owner_publish(&projection,receiver_view,now);if(!r){client=receiver_view->client;age=now-receiver_view->client_heartbeat;r=cp_projection_input_owner_take(&projection,receiver_view,&work_item,now);}if(!input_unlock())return 0;if(r!=CP_PI_OK&&r!=CP_PI_WAIT)return 0;
 if(!r){r=cp_projection_input_owner_apply(&projection,&work_item,now);if(r!=CP_PI_OK&&r!=CP_PI_WAIT)return 0;cross_record[6]++;if(client==88&&age>=1000&&!work_item.client){cross_record[10]=1;cross_record[11]=age;}if(!input_lock())return 0;ack=cp_projection_input_owner_ack(&projection,receiver_view,&work_item,r,now);if(!input_unlock())return 0;if(ack!=CP_PI_OK&&ack!=CP_PI_WAIT&&ack!=CP_PI_STALE)return 0;}
 r=cp_touch_input_step(&native_touch,now);return r==CP_EVENT_OK||r==CP_EVENT_WAIT;
}
static uint32_t touch_send(uint32_t stage,uint32_t*sequence){if(stage_sent<=stage){if(!write(NW("\\DiskB\\cross-input-stage.bin"),&stage,4))return CP_EVENT_INVALID;stage_sent=stage+1;}if(native_touch.submitted<=stage)return CP_EVENT_WAIT;*sequence=stage+1;return 0;}
static void touch_stop(void){uint32_t ui[32]={0},n=0,code=259;CPNH f=0;cross_record[7]=sizeof(*receiver_view);cross_record[8]=sizeof projection;cross_record[9]=sizeof work_item;cross_record[12]=native_touch.submitted;cross_record[13]=native_touch.down;
 if(child_started&&GetExitCodeProcess(child[0],&code)&&code!=259&&WaitForSingleObject(child[0],0)==0){cross_record[14]=code;cross_record[15]=1;cross_record[16]=CloseHandle(child[1])!=0;cross_record[17]=CloseHandle(child[0])!=0;child[0]=child[1]=0;}
 f=CreateFileW(NW("\\DiskB\\cross-ui-info.bin"),0x80000000u,1,0,3,0,0);if(f!=(CPNH)0xffffffffu){if(!ReadFile(f,ui,sizeof ui,&n,0)||n!=sizeof ui)cross_record[29]=1;CloseHandle(f);}else cross_record[29]=2;
 cross_record[26]=ui[3]==cross_record[4];cross_record[27]=ui[10];cross_record[28]=ui[14];cross_record[30]=ui[18];if(input_lock()){cross_record[23]=receiver_view->last_sequence;cross_record[24]=receiver_view->cancel_serial;cross_record[25]=receiver_view->client;cp_projection_input_owner_stop(&projection,receiver_view);cross_record[18]=erased(&projection,sizeof projection);cross_record[19]=erased(receiver_view,sizeof(*receiver_view));if(!input_unlock())cross_record[29]=3;}else cross_record[29]=4;
 if(receiver_view){cross_record[20]=UnmapViewOfFile(receiver_view)!=0;receiver_view=0;}cross_record[21]=CloseHandle(input_mapping)!=0;cross_record[22]=CloseHandle(input_mutex)!=0;cross_record[31]=DestroyWindow(identity_window)&&UnregisterClassW(NW("AzeraReceiverInputIdentity"),identity_instance);write(NW("\\DiskB\\cross-input-info.bin"),cross_record,sizeof cross_record);
}
