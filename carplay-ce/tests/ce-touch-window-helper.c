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
static CP_TOUCH_INPUT native_touch;static CPNH touch_window,touch_instance;static uint32_t touch_record[16]={0x54575a41,1};
static int32_t touch_proc(CPNH h,uint32_t msg,uint32_t w,int32_t l){if(native_touch.active&&(msg==0x201||msg==0x200||msg==0x202||msg==8||msg==0x1f||msg==0x215)){touch_record[3]++;return (int32_t)cp_touch_input_ce_message(&native_touch,msg,w,(uint32_t)l);}return DefWindowProcW(h,msg,w,l);}
static uint32_t touch_start(CP_EVENT_SERVICE*s){CP_TOUCH_VIEWPORT v={100,40,600,360,800,480};TOUCH_WNDCLASS wc={0};if(cp_touch_input_begin(&native_touch,s,&v))return 0;touch_instance=GetModuleHandleW(0);wc.proc=touch_proc;wc.instance=touch_instance;wc.name=NW("AzeraTouchInputLab");if(!RegisterClassW(&wc))return 0;touch_window=CreateWindowExW(0,wc.name,NW("CarPlay input lab"),0,0,0,800,480,0,0,touch_instance,0);touch_record[2]=touch_window!=0;return touch_record[2];}
static uint32_t touch_send(uint32_t stage,uint32_t*sequence){uint32_t r;if(!native_touch.count){if(stage==0){if(SendMessageW(touch_window,0x201,0,100|(40<<16)))return CP_EVENT_INVALID;}else if(stage==1){if(SendMessageW(touch_window,0x202,0,699|(399<<16)))return CP_EVENT_INVALID;}else{if(SendMessageW(touch_window,0x201,0,400|(220<<16))||SendMessageW(touch_window,8,0,0))return CP_EVENT_INVALID;}}
 r=cp_touch_input_step(&native_touch,GetTickCount());if(!r)*sequence=native_touch.next_sequence;return r;}
static void touch_stop(void){touch_record[4]=native_touch.captured;touch_record[5]=native_touch.submitted;touch_record[6]=native_touch.next_sequence;touch_record[7]=native_touch.down;touch_record[8]=native_touch.count;touch_record[9]=sizeof native_touch;cp_touch_input_stop(&native_touch);touch_record[10]=erased(&native_touch,sizeof native_touch);if(touch_window){touch_record[11]=DestroyWindow(touch_window)!=0;touch_window=0;}touch_record[12]=UnregisterClassW(NW("AzeraTouchInputLab"),touch_instance)!=0;write(NW("\\DiskB\\touch-window-info.bin"),touch_record,sizeof touch_record);}
