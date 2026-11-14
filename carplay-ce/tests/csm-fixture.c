/* Explicit synthetic identity and credential bytes; no usable MFi credentials. */
#include "csm.c"
#include "csm-control.c"
CP_CSM_BUILD build;CP_CSM_STREAM stream;CP_CSM_VIEW view;CP_CONTROL control;
static CP_CSM_IDENTITY identity={"Azera Headunit","AzeraCE","Community","LAB-ONLY-0001","0.1","EMULATED","en",1,1,0};
static CP_CTRL_JOB job;static uint8_t wire[CP_CSM_MAX];static uint32_t wire_bytes,token;
uint8_t id_frame[CP_CSM_MAX],certificate_frame[CP_CSM_MAX],signature_frame[CP_CSM_MAX];uint32_t id_bytes,certificate_bytes,signature_bytes;
static const uint8_t fixture_certificate[]={0x46,0x49,0x58,0x54,0x55,0x52,0x45,0,1,2,3};
static const uint8_t fixture_signature[]={0x4e,0x4f,0x54,0x2d,0x41,0x2d,0x53,0x49,0x47,0x4e,0x41,0x54,0x55,0x52,0x45};
uint32_t Seed(void){cp_control_stop(&control);return cp_control_init(&control,&identity,23);}
uint32_t Identity(void){return cp_csm_identification(&build,&identity);}
uint32_t Size(void){return sizeof(CP_CONTROL)+sizeof(CP_CSM_STREAM);}
uint32_t BuildBytes(void){return build.bytes;}
uint32_t ViewCount(void){return view.count;}
uint32_t Message(uint32_t id,uint32_t now){cp_csm_begin(&build,id);return cp_control_message(&control,23,build.data,build.bytes,now);}
static int output(uint32_t id){return !cp_control_output(&control,wire,sizeof wire,&wire_bytes,&token)&&!cp_csm_parse(wire,wire_bytes,&view)&&view.id==id;}
static int certificate(uint32_t now){if(Message(0xaa00,now)||cp_control_request(&control,&job))return 0;if(cp_control_complete(&control,23,job.token,fixture_certificate,sizeof fixture_certificate,now)||!output(0xaa01))return 0;return !cp_control_sent(&control,23,token);}
static uint32_t challenge(uint32_t now,uint32_t length,int duplicate){uint8_t data[128];uint32_t i;for(i=0;i<128;i++)data[i]=(uint8_t)i;cp_csm_begin(&build,0xaa02);cp_csm_add(&build,0,data,length);if(duplicate)cp_csm_add(&build,0,data,length);return cp_control_message(&control,23,build.data,build.bytes,now);}
uint32_t ControlTests(void){uint32_t bits=0,r,n,t,i;const CP_CSM_PARAM*p;
 if(!Seed()&&cp_control_init(&control,&identity,24)==CP_CSM_WAIT&&control.epoch==23)bits|=1;
 Seed();if(Message(0x1d02,0)==CP_CSM_INVALID&&Message(0xaa05,0)==CP_CSM_INVALID&&control.auth==CP_CTRL_AUTH_NONE&&control.identification==CP_CTRL_ID_NONE)bits|=2;
 Seed();if(!Message(0x1d00,1)&&output(0x1d01)){id_bytes=wire_bytes;csm_copy(id_frame,wire,wire_bytes);t=token;
  if(cp_control_output(&control,wire,1,&n,&token)==CP_CSM_LIMIT&&cp_control_sent(&control,23,t+1)==CP_CSM_STALE&&output(0x1d01)&&token==t&&!cp_control_sent(&control,23,t)&&!Message(0x1d02,2)&&control.identification==CP_CTRL_ID_ACCEPTED)bits|=4;}
 if(!Message(0xaa00,3)&&!cp_control_request(&control,&job)&&job.kind==CP_CTRL_CERTIFICATE&&!job.bytes&&cp_control_request(&control,&job)==CP_CSM_WAIT){
  t=job.token;if(cp_control_complete(&control,24,t,fixture_certificate,sizeof fixture_certificate,4)==CP_CSM_STALE&&cp_control_complete(&control,23,t+1,fixture_certificate,sizeof fixture_certificate,4)==CP_CSM_STALE&&!cp_control_complete(&control,23,t,fixture_certificate,sizeof fixture_certificate,4)&&output(0xaa01)){
   certificate_bytes=wire_bytes;csm_copy(certificate_frame,wire,wire_bytes);p=cp_csm_find(&view,0);if(p&&p->bytes==sizeof fixture_certificate&&Message(0xaa05,4)==CP_CSM_INVALID&&!cp_control_sent(&control,23,token))bits|=8;}}
 if(!challenge(5,128,0)&&!cp_control_request(&control,&job)&&job.kind==CP_CTRL_SIGNATURE&&job.bytes==128){for(i=0;i<128&&job.challenge[i]==i;i++);if(i==128)bits|=16;}
 if(!cp_control_complete(&control,23,job.token,fixture_signature,sizeof fixture_signature,6)&&output(0xaa03)){
  signature_bytes=wire_bytes;csm_copy(signature_frame,wire,wire_bytes);if(Message(0xaa05,6)==CP_CSM_INVALID&&!cp_control_sent(&control,23,token)&&!Message(0xaa05,7)&&control.auth==CP_CTRL_AUTH_OK)bits|=32;}
 Seed();certificate(0);if(challenge(1,32,1)==CP_CSM_INVALID&&control.auth==CP_CTRL_CERT_SENT)bits|=64;
 Seed();if(challenge(1,32,0)==CP_CSM_INVALID&&control.auth==CP_CTRL_AUTH_NONE)bits|=128;
 Seed();Message(0xaa00,0);cp_control_request(&control,&job);if(!cp_control_provider_failed(&control,23,job.token,1)&&control.auth==CP_CTRL_AUTH_FAILED&&!control.job.kind&&!control.output_token&&Message(0xaa05,2)==CP_CSM_DEAD)bits|=256;
 Seed();Message(0xaa00,0xfffffff0u);cp_control_request(&control,&job);r=cp_control_tick(&control,24,20000);if(r==CP_CSM_STALE&&control.job.kind&&cp_control_tick(&control,23,9983)==0&&cp_control_complete(&control,23,job.token,fixture_certificate,sizeof fixture_certificate,9984)==CP_CSM_DEAD&&control.auth==CP_CTRL_AUTH_FAILED)bits|=512;
 Seed();Message(0xaa00,0);cp_control_request(&control,&job);Message(0x1d00,1);if(!Message(0xaa04,2)&&!control.output_token&&!control.job.kind&&control.auth==CP_CTRL_AUTH_FAILED)bits|=1024;
 Seed();Message(0x1d00,0);output(0x1d01);cp_control_sent(&control,23,token);cp_csm_begin(&build,0x1d03);cp_csm_add(&build,0,0,0);cp_csm_add(&build,3,0,0);if(!cp_control_message(&control,23,build.data,build.bytes,1)&&control.identification==CP_CTRL_ID_REJECTED&&control.rejected_fields==9)bits|=2048;
 Seed();Message(0xaa00,0);cp_control_request(&control,&job);t=job.token;Message(0x1d00,1);if(cp_control_complete(&control,23,t,fixture_certificate,sizeof fixture_certificate,2)==CP_CSM_WAIT&&output(0x1d01)&&!cp_control_sent(&control,23,token)&&!cp_control_complete(&control,23,t,fixture_certificate,sizeof fixture_certificate,3))bits|=4096;
 cp_control_stop(&control);for(i=0;i<sizeof control.output.data&&control.output.data[i]==0;i++);if(!control.active&&!control.output_token&&!control.job.kind&&i==sizeof control.output.data)bits|=8192;
 Seed();if(!Message(0xeeee,0)&&control.unknown_messages==1&&control.auth==CP_CTRL_AUTH_NONE)bits|=16384;
 cp_control_stop(&control);identity.usb_interface=256;r=cp_control_init(&control,&identity,23);identity.usb_interface=1;if(r==CP_CSM_INVALID&&!control.active){Seed();Message(0xaa00,0);cp_control_request(&control,&job);t=job.token;Seed();Message(0xaa00,0);cp_control_request(&control,&job);if(job.token!=t&&cp_control_complete(&control,23,t,fixture_certificate,sizeof fixture_certificate,1)==CP_CSM_STALE)bits|=32768;}
 return bits;
}
uint32_t StreamTests(void){uint32_t bits=0,i,r,used,n;uint8_t f[]={0x40,0x40,0,6,0x1d,0},pair[12];csm_copy(pair,f,6);csm_copy(pair+6,f,6);
 cp_csm_stream_init(&stream,23);for(i=0;i<6;i++){r=cp_csm_feed(&stream,23,f+i,1,i,&used);if(used!=1||(i<5?r!=CP_CSM_WAIT:r!=0))break;}if(i==6&&stream.ready)bits|=1;
 if(cp_csm_feed(&stream,23,pair,12,7,&used)==CP_CSM_WAIT&&!used&&cp_csm_take(&stream,wire,5,&n)==CP_CSM_LIMIT&&stream.ready&&!cp_csm_take(&stream,wire,sizeof wire,&n)&&n==6)bits|=2;
 cp_csm_stream_init(&stream,23);if(!cp_csm_feed(&stream,23,pair,12,0,&used)&&used==6&&!cp_csm_take(&stream,wire,sizeof wire,&n)&&!cp_csm_feed(&stream,23,pair+6,6,1,&used)&&used==6)bits|=4;
 cp_csm_stream_init(&stream,23);cp_csm_feed(&stream,23,f,3,0xfffffff0u,&used);if(!cp_csm_tick(&stream,23,7984)&&cp_csm_tick(&stream,23,7985)==CP_CSM_DEAD&&!stream.bytes&&!stream.ready)bits|=8;
 cp_csm_stream_init(&stream,23);if(cp_csm_feed(&stream,24,f,6,0,&used)==CP_CSM_STALE&&!used&&!stream.bytes)bits|=16;
 f[0]=0x41;cp_csm_stream_init(&stream,23);if(cp_csm_feed(&stream,23,f,6,0,&used)==CP_CSM_INVALID&&cp_csm_feed(&stream,23,pair,6,1,&used)==CP_CSM_INVALID&&!used)bits|=32;
 f[0]=0x40;f[2]=0x20;f[3]=1;cp_csm_stream_init(&stream,23);if(cp_csm_feed(&stream,23,f,6,0,&used)==CP_CSM_LIMIT&&!stream.bytes)bits|=64;
 cp_csm_stream_init(&stream,23);cp_csm_stop(&stream);if(cp_csm_feed(&stream,23,pair,6,0,&used)==CP_CSM_DEAD&&!used)bits|=128;
 return bits;
}
