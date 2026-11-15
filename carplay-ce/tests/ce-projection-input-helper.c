/* Original-ROM test window: messages travel through CE's real window manager. */
typedef int32_t (*TOUCH_WNDPROC)(CPNH,uint32_t,uint32_t,int32_t);
typedef struct {uint32_t style;TOUCH_WNDPROC proc;int32_t class_extra,window_extra;CPNH instance,icon,cursor,brush;const CPNW*menu,*name;} TOUCH_WNDCLASS;
extern CPNH GetModuleHandleW(const CPNW*);
extern uint16_t RegisterClassW(const TOUCH_WNDCLASS*);
extern CPNH CreateWindowExW(uint32_t,const CPNW*,const CPNW*,uint32_t,int32_t,int32_t,int32_t,int32_t,CPNH,CPNH,CPNH,void*);
extern int32_t DefWindowProcW(CPNH,uint32_t,uint32_t,int32_t);
extern int32_t SendMessageW(CPNH,uint32_t,uint32_t,int32_t);
extern int DestroyWindow(CPNH);
extern int UnregisterClassW(const CPNW*,CPNH);
extern CPNH CreateMutexW(void*,int,const CPNW*);
extern uint32_t WaitForSingleObject(CPNH,uint32_t);
extern int ReleaseMutex(CPNH);
extern CPNH CreateFileMappingW(CPNH,void*,uint32_t,uint32_t,uint32_t,const CPNW*);
extern void* MapViewOfFile(CPNH,uint32_t,uint32_t,uint32_t,uint32_t);
extern int UnmapViewOfFile(void*);
static CP_PROJECTION_INPUT_OWNER projection;static CP_PROJECTION_INPUT_WORK work_item;
static CP_PROJECTION_INPUT_SHARED *receiver_view,*ui_view;static CPNH input_mutex,input_mapping,touch_window,touch_instance;
static uint32_t touch_record[16]={0x54575a41,1},projection_record[16]={0x49575a41,1},stage_sent;
#define native_touch projection.touch
static uint32_t input_unlock(void){return ReleaseMutex(input_mutex)!=0;}
static uint32_t input_lock(void){return WaitForSingleObject(input_mutex,0)==0;}
static uint32_t input_process(void){uint32_t result,ack;if(!input_lock())return 0;result=cp_projection_input_owner_take(&projection,receiver_view,&work_item,GetTickCount());if(!input_unlock())return 0;if(result==CP_PI_WAIT)return 1;if(result)return 0;
 result=cp_projection_input_owner_apply(&projection,&work_item,GetTickCount());projection_record[4]++;if(!input_lock())return 0;ack=cp_projection_input_owner_ack(&projection,receiver_view,&work_item,result,GetTickCount());if(!input_unlock())return 0;return !ack&&!result;}
static int32_t touch_proc(CPNH h,uint32_t msg,uint32_t w,int32_t l){uint32_t r,kind;int32_t x=(int16_t)((uint32_t)l&65535),y=(int16_t)((uint32_t)l>>16);(void)w;if(ui_view&&(msg==0x201||msg==0x200||msg==0x202||msg==8||msg==0x1f||msg==0x215)){touch_record[3]++;if(!input_lock())return CP_PI_WAIT;
 if(msg==8||msg==0x1f||msg==0x215)r=cp_projection_input_cancel(ui_view,900,projection.epoch,1,77,0,GetTickCount());else{kind=msg==0x201?CP_PI_DOWN:msg==0x202?CP_PI_UP:CP_PI_MOVE;r=cp_projection_input_submit(ui_view,900,projection.epoch,1,77,kind,x,y,GetTickCount());}if(!input_unlock())return CP_PI_INVALID;return (int32_t)r;}return DefWindowProcW(h,msg,w,l);}
static uint32_t touch_start(CP_EVENT_SERVICE*s){CP_TOUCH_VIEWPORT v={100,40,600,360,800,480};TOUCH_WNDCLASS wc={0};if(cp_projection_input_owner_begin(&projection,s,&v,900,1))return 0;
 input_mutex=CreateMutexW(0,0,CP_PROJECTION_INPUT_LOCK);if(!input_mutex)return 0;input_mapping=CreateFileMappingW((CPNH)0xffffffffu,0,4,0,sizeof(*receiver_view),CP_PROJECTION_INPUT_MAP);if(!input_mapping)return 0;receiver_view=MapViewOfFile(input_mapping,2,0,0,sizeof(*receiver_view));ui_view=MapViewOfFile(input_mapping,2,0,0,sizeof(*ui_view));if(!receiver_view||!ui_view)return 0;projection_record[2]=receiver_view==ui_view;
 if(!input_lock())return 0;if(cp_projection_input_owner_publish(&projection,receiver_view,GetTickCount())||cp_projection_input_claim(ui_view,900,s->epoch,1,77,GetTickCount()))return 0;projection_record[3]=ui_view->client==receiver_view->client&&receiver_view->client==77;if(!input_unlock())return 0;
 touch_instance=GetModuleHandleW(0);wc.proc=touch_proc;wc.instance=touch_instance;wc.name=NW("AzeraTouchInputLab");if(!RegisterClassW(&wc))return 0;touch_window=CreateWindowExW(0,wc.name,NW("CarPlay input lab"),0,0,0,800,480,0,0,touch_instance,0);touch_record[2]=touch_window!=0;return touch_record[2];}
static uint32_t touch_send(uint32_t stage,uint32_t*sequence){uint32_t r;if(stage_sent<=stage){if(!input_lock())return CP_EVENT_WAIT;r=cp_projection_input_owner_publish(&projection,receiver_view,GetTickCount());if(!input_unlock()||r)return CP_EVENT_INVALID;
 if(stage==0){if(SendMessageW(touch_window,0x201,0,100|(40<<16)))return CP_EVENT_INVALID;}else if(stage==1){if(SendMessageW(touch_window,0x202,0,699|(399<<16)))return CP_EVENT_INVALID;}else{if(SendMessageW(touch_window,0x201,0,400|(220<<16))||!input_process()||SendMessageW(touch_window,8,0,0))return CP_EVENT_INVALID;}stage_sent=stage+1;}
 if(!input_process())return CP_EVENT_INVALID;r=cp_touch_input_step(&native_touch,GetTickCount());if(!r)*sequence=native_touch.next_sequence;return r;}
static void touch_stop(void){touch_record[4]=native_touch.captured;touch_record[5]=native_touch.submitted;touch_record[6]=native_touch.next_sequence;touch_record[7]=native_touch.down;touch_record[8]=native_touch.count;touch_record[9]=sizeof native_touch;
 projection_record[5]=sizeof(*receiver_view);projection_record[6]=sizeof projection;projection_record[7]=sizeof work_item;if(input_lock()){projection_record[8]=receiver_view->last_sequence;projection_record[9]=receiver_view->cancel_serial;cp_projection_input_owner_stop(&projection,receiver_view);projection_record[10]=erased(&projection,sizeof projection);projection_record[11]=erased(ui_view,sizeof(*ui_view));if(!input_unlock())projection_record[15]=1;}else projection_record[15]=2;
 touch_record[10]=erased(&native_touch,sizeof native_touch);if(touch_window){touch_record[11]=DestroyWindow(touch_window)!=0;touch_window=0;}touch_record[12]=UnregisterClassW(NW("AzeraTouchInputLab"),touch_instance)!=0;
 if(ui_view){projection_record[12]=UnmapViewOfFile(ui_view)!=0;ui_view=0;}if(receiver_view){projection_record[13]=UnmapViewOfFile(receiver_view)!=0;receiver_view=0;}projection_record[14]=CloseHandle(input_mapping)&&CloseHandle(input_mutex);write(NW("\\DiskB\\touch-window-info.bin"),touch_record,sizeof touch_record);write(NW("\\DiskB\\projection-input-info.bin"),projection_record,sizeof projection_record);}
