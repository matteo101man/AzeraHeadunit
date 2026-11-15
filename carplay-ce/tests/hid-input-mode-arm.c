#include "hid-input-mode.h"
CP_HID_INPUT_MODE hid_mode;CP_BP_VIEW hid_parser;uint32_t mode_meta[12];
/* @SERVICE_FIXTURE@ */
uint32_t Mode(uint32_t op){uint32_t i,clean=1;switch(op){
case 0:return cp_hid_mode_begin(&hid_mode,&service);
case 1:return cp_hid_mode_ready(&hid_mode);
case 2:cp_hid_mode_stop(&hid_mode);cp_bpv_stop(&hid_parser);return 0;
case 3:for(i=0;i<sizeof hid_parser;i++)if(((uint8_t*)&hid_parser)[i])clean=0;mode_meta[0]=hid_mode.epoch;mode_meta[1]=hid_mode.generation;mode_meta[2]=hid_mode.active;mode_meta[3]=hid_mode.armed;mode_meta[4]=hid_mode.accepted;mode_meta[5]=hid_mode.changes;mode_meta[6]=sizeof hid_mode;mode_meta[7]=clean;mode_meta[8]=hid_mode.service!=0;return 0;
case 4:channel.encrypted=0;return 0;
case 5:channel.encrypted=1;return 0;
case 6:hid_mode.accepted=0xffffffffu;return 0;
case 7:codec_view.body.offset=0xffffffffu;return cp_hid_mode_request(&hid_mode,&hid_parser,input,&codec_view);
case 8:return cp_hid_mode_request(&hid_mode,&hid_parser,0,0);
}return 99;}
