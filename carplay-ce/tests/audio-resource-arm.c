#include "media-resources.h"
#include "audio-resource-gate.h"
CP_MEDIA_RESOURCES resources;CP_AUDIO_RESOURCE_GATE gate;CP_BP_VIEW resource_parser;uint32_t factory_lease=7,mode_meta[24];
/* @SERVICE_FIXTURE@ */
uint32_t Mode(uint32_t op){uint32_t i,clean=1;switch(op){
case 0:return cp_media_resources_begin(&resources,&service);
case 1:return cp_audio_resource_allowed(&resources.audio);
case 2:cp_audio_resource_gate_stop(&gate);cp_media_resources_stop(&resources);cp_bpv_stop(&resource_parser);factory_lease=7;return 0;
case 3:for(i=0;i<sizeof resource_parser;i++)if(((uint8_t*)&resource_parser)[i])clean=0;mode_meta[0]=resources.audio.epoch;mode_meta[1]=resources.audio.generation;mode_meta[2]=resources.audio.active;mode_meta[3]=resources.audio.known;mode_meta[4]=resources.audio.entity;mode_meta[5]=resources.audio.permanent;mode_meta[6]=sizeof resources.audio;mode_meta[7]=clean;mode_meta[8]=resources.audio.service!=0;mode_meta[9]=resources.audio.accepted;mode_meta[10]=resources.audio.revision;mode_meta[11]=cp_screen_resource_allowed(&resources.screen);mode_meta[12]=gate.output_lease;mode_meta[13]=gate.next_generation;mode_meta[14]=gate.grants;mode_meta[15]=gate.revocations;mode_meta[16]=gate.active;mode_meta[17]=resources.screen.revision;mode_meta[18]=resources.screen.entity;mode_meta[19]=sizeof gate;return 0;
case 4:channel.encrypted=0;return 0;
case 5:channel.encrypted=1;return 0;
case 6:resources.audio.accepted=0xffffffffu;return 0;
case 7:codec_view.body.offset=0xffffffffu;return cp_media_resources_request(&resources,&resource_parser,input,&codec_view);
case 8:return cp_media_resources_request(&resources,&resource_parser,0,0);
case 9:resources.audio.revision=0xffffffffu;return 0;
case 10:return cp_audio_resource_gate_begin(&gate,&resources.audio,&factory_lease);
case 11:return cp_audio_resource_gate_step(&gate);
case 12:factory_lease=0;return 0;
case 13:factory_lease=8;return 0;
case 14:cp_audio_resource_gate_stop(&gate);return 0;
case 15:gate.next_generation=0xffffffffu;return 0;
case 16:gate.next_generation=0;return 0;
case 17:channel.pair.state=CP_PV_VERIFIED;return 0;
case 18:channel.cipher.active=0;return 0;
case 19:return cp_audio_resource_gate_begin(&gate,&resources.audio,&gate.output_lease);
case 20:return cp_audio_resource_gate_begin(&gate,&resources.audio,(const uint32_t*)&resources.audio.entity);
case 21:channel.input_closed=1;return 0;
case 22:channel.pair.epoch++;return 0;
case 23:channel.cipher.epoch++;return 0;
}return 99;}
