/* @EVENT_OWNER_FIXTURE@ */
#include "event-service.h"
CP_EVENT_SERVICE service;uint32_t request_enabled=1,handler_status=200,request_calls,response_calls,response_sequences[16],response_statuses[16],response_lengths[16],command_sequence,night,service_meta[32];uint8_t response_copy[16][512];
CP_EVENT_MESSAGE codec;CP_EVENT_MESSAGE_VIEW codec_view;uint32_t codec_used,codec_meta[16];
static uint32_t on_request(void*u,uint32_t e,const uint8_t*p,const CP_EVENT_MESSAGE_VIEW*v){(void)u;(void)e;(void)p;(void)v;request_calls++;return handler_status;}
static void on_response(void*u,uint32_t e,uint32_t seq,uint32_t status,const uint8_t*p,const CP_EVENT_MESSAGE_VIEW*v){uint32_t i,n=v->bytes;(void)u;(void)e;if(response_calls<16){response_sequences[response_calls]=seq;response_statuses[response_calls]=status;response_lengths[response_calls]=n;if(n>512)n=512;for(i=0;i<n;i++)response_copy[response_calls][i]=p[i];}response_calls++;}
static uint32_t service_erased(void){uint32_t i;const uint8_t*p=(const uint8_t*)&service.message,*t=(const uint8_t*)&service.message.next_token;for(i=0;i<sizeof service.message;i++)if(!(p+i>=t&&p+i<t+4)&&p[i])return 0;for(i=0;i<sizeof service.tx;i++)if(((uint8_t*)&service.tx)[i])return 0;for(i=0;i<sizeof service.plist;i++)if(((uint8_t*)&service.plist)[i])return 0;for(i=0;i<sizeof service.pending;i++)if(((uint8_t*)service.pending)[i])return 0;return !service.active&&!service.event&&!service.lease&&!service.config.request&&!service.config.response&&!service.config.user&&!service.inflight;}
uint32_t Run(uint32_t op){uint32_t i;CP_EVENT_SERVICE_CONFIG cfg={request_enabled?on_request:0,on_response,(void*)0x5555};switch(op){
case 60:return cp_event_service_begin(&service,&event,&cfg);
case 61:return cp_event_service_step(&service,now);
case 62:return cp_event_service_hid(&service,0x2a2a2a2a,input,input_bytes,now,&command_sequence);
case 63:return cp_event_service_night(&service,night,now,&command_sequence);
case 64:cp_event_service_stop(&service);return 0;
case 65:service_meta[0]=service.active;service_meta[1]=service.inflight;service_meta[2]=service.next_sequence;service_meta[3]=service.commands;service_meta[4]=service.committed;service_meta[5]=service.requests;service_meta[6]=service.responses;service_meta[7]=service.ignored;service_meta[8]=service.informational;service_meta[9]=service.handler_errors;service_meta[10]=service.message.bytes;service_meta[11]=service.message.ready;service_meta[12]=service.tx.bytes;service_meta[13]=service.delivery_slot;service_meta[14]=request_calls;service_meta[15]=response_calls;service_meta[16]=sizeof service;service_meta[17]=sizeof service.message;service_meta[18]=service_erased();service_meta[19]=service.error;service_meta[20]=event.active;service_meta[21]=output_bytes;service_meta[22]=command_sequence;return 0;
case 68:return service_erased();
case 69:{CP_BP_ENTRY field={(const uint8_t*)"data",4,{CP_BP_DATA,input_bytes,0,input}};CP_BP_VALUE root={CP_BP_DICT,1,0,&field};return cp_event_service_command(&service,&root,now,&command_sequence);}
case 70:cp_event_service_stop(&service);cp_crypto_wipe(&service,sizeof service);request_enabled=1;handler_status=200;request_calls=response_calls=command_sequence=night=0;for(i=0;i<16;i++)response_sequences[i]=response_statuses[i]=response_lengths[i]=0;cp_crypto_wipe(response_copy,sizeof response_copy);return EventCoreRun(50);
case 73:event.epoch=72;event.generation=2;lease=2;return 0;
case 74:service.next_sequence=0xffffffffu;return 0;
case 80:return cp_event_message_begin(&codec,epoch);
case 81:return cp_event_message_feed(&codec,epoch,input,input_bytes,&codec_used,now);
case 82:{uint32_t r=cp_event_message_view(&codec,epoch,&view,&codec_view,&view_token,now);view_bytes=r?0:codec_view.bytes;return r;}
case 83:return cp_event_message_consume(&codec,epoch,token,now);
case 84:return cp_event_message_eof(&codec,epoch,now);
case 85:return cp_event_message_tick(&codec,epoch,now);
case 86:cp_event_message_stop(&codec);return 0;
case 87:codec_meta[0]=codec.active;codec_meta[1]=codec.bytes;codec_meta[2]=codec.ready;codec_meta[3]=codec.view.kind;codec_meta[4]=codec.view.status;codec_meta[5]=codec.next_token;codec_meta[6]=codec.token;codec_meta[7]=codec.error;codec_meta[8]=codec.view.body.bytes;return 0;
case 88:cp_event_message_stop(&codec);cp_crypto_wipe(&codec,sizeof codec);epoch=71;now=1000;return 0;
case 89:codec.next_token=0xffffffffu;return 0;
}return EventCoreRun(op);}
