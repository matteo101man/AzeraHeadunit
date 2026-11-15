#include "screen-resource.h"
CP_SCREEN_RESOURCE resource;CP_BP_VIEW resource_parser;uint32_t mode_meta[12];
/* @SERVICE_FIXTURE@ */
uint32_t Mode(uint32_t op){uint32_t i,clean=1;switch(op){
case 0:return cp_screen_resource_begin(&resource,&service);
case 1:return cp_screen_resource_allowed(&resource);
case 2:cp_screen_resource_stop(&resource);cp_bpv_stop(&resource_parser);return 0;
case 3:for(i=0;i<sizeof resource_parser;i++)if(((uint8_t*)&resource_parser)[i])clean=0;mode_meta[0]=resource.epoch;mode_meta[1]=resource.generation;mode_meta[2]=resource.active;mode_meta[3]=resource.known;mode_meta[4]=resource.entity;mode_meta[5]=resource.permanent;mode_meta[6]=sizeof resource;mode_meta[7]=clean;mode_meta[8]=resource.service!=0;mode_meta[9]=resource.accepted;mode_meta[10]=resource.revision;return 0;
case 4:channel.encrypted=0;return 0;
case 5:channel.encrypted=1;return 0;
case 6:resource.accepted=0xffffffffu;return 0;
case 7:codec_view.body.offset=0xffffffffu;return cp_screen_resource_request(&resource,&resource_parser,input,&codec_view);
case 8:return cp_screen_resource_request(&resource,&resource_parser,0,0);
case 9:resource.revision=0xffffffffu;return 0;
}return 99;}
