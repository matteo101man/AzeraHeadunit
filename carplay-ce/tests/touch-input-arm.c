/* @SERVICE_FIXTURE@ */
#include "touch-input.h"
CP_TOUCH_INPUT touch;CP_TOUCH_VIEWPORT viewport={100,40,600,360,800,480};
CP_HID_CONTACT contacts[2];uint8_t descriptor[109],report[12];CP_BP_BUILD device;
uint32_t contact_count,x_max=800,y_max=480,kind,x,y,message,wparam,lparam,touch_meta[32];char display_uuid[96]="azera-main";
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 100:return cp_touch_input_begin(&touch,&service,&viewport);
 case 101:return cp_touch_input_pointer(&touch,kind,(int32_t)x,(int32_t)y);
 case 102:return cp_touch_input_step(&touch,now);
 case 103:return cp_touch_input_ce_message(&touch,message,wparam,lparam);
 case 104:cp_touch_input_stop(&touch);return 0;
 case 105:touch_meta[0]=touch.active;touch_meta[1]=touch.down;touch_meta[2]=touch.count;touch_meta[3]=touch.cancel_pending;touch_meta[4]=touch.captured;touch_meta[5]=touch.coalesced;touch_meta[6]=touch.overflows;touch_meta[7]=touch.submitted;touch_meta[8]=touch.next_sequence;touch_meta[9]=touch.x;touch_meta[10]=touch.y;touch_meta[11]=sizeof touch;return 0;
 case 106:for(i=0;i<sizeof touch;i++)if(((uint8_t*)&touch)[i])return 0;return 1;
 case 107:return cp_hid_touch_descriptor(descriptor,x_max,y_max);
 case 108:return cp_hid_touch_report(report,contacts,contact_count);
 case 109:return cp_hid_touch_device(&device,x_max,y_max,display_uuid);
 }return ServiceRun(op);}
