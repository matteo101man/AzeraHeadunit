/* Production control/provider coordinator with explicit provider boundaries. */
#include "csm.c"
#include "csm-control.c"
#include "mfi-control.c"
static CP_CONTROL control;static CP_MFI_CLIENT client;static CP_MFI_CONTROL bridge;static CP_CSM_BUILD packet;
static CP_CSM_IDENTITY identity={"Azera Headunit","AzeraCE","Community","LAB-ONLY-0001","0.1","EMULATED","en",1,1,0};
static uint32_t starts,takes,stops,start_mode,step_mode,take_mode;static uint8_t challenge[128];static uint32_t challenge_bytes;
uint32_t cp_mfi_start(CP_MFI_CLIENT*c,uint32_t epoch,uint32_t token,uint32_t op,const uint8_t*p,uint32_t n,uint32_t now){(void)now;starts++;if(start_mode)return start_mode;c->epoch=epoch;c->token=token;c->operation=op;c->state=CP_MFI_CONNECTING;challenge_bytes=n;csm_copy(challenge,p,n);return 0;}
uint32_t cp_mfi_step(CP_MFI_CLIENT*c,uint32_t epoch,uint32_t now){(void)c;(void)epoch;(void)now;return step_mode;}
uint32_t cp_mfi_take(CP_MFI_CLIENT*c,uint32_t epoch,uint32_t token,uint8_t*out,uint32_t cap,uint32_t*n){uint32_t i;(void)epoch;(void)token;takes++;if(take_mode)return take_mode;if(cap<128)return CP_MFI_LIMIT;for(i=0;i<128;i++)out[i]=(uint8_t)i;*n=128;c->state=CP_MFI_IDLE;return 0;}
void cp_mfi_stop(CP_MFI_CLIENT*c){stops++;c->bound=0;c->state=CP_MFI_STOPPED;}
static void message(uint32_t id){cp_csm_begin(&packet,id);cp_control_message(&control,23,packet.data,packet.bytes,0);}
static int seed(void){cp_mfi_control_stop(&bridge);csm_zero(&bridge,sizeof bridge);cp_control_stop(&control);csm_zero(&client,sizeof client);cp_control_init(&control,&identity,23);client.bound=1;client.epoch=23;starts=takes=stops=start_mode=step_mode=take_mode=challenge_bytes=0;return cp_mfi_control_start(&bridge,&control,&client,23)==0;}
uint32_t Run(void){uint32_t bits=0,r,t,i;
 if(seed()&&bridge.active&&bridge.control==&control&&bridge.client==&client)bits|=1;
 seed();message(0xaa00);step_mode=CP_MFI_WAIT;r=cp_mfi_control_step(&bridge,1);if(r==CP_CSM_WAIT&&starts==1&&bridge.started&&bridge.submitted==1&&client.operation==CP_MFI_CERT&&control.job_taken)bits|=2;
 seed();message(0xaa00);start_mode=CP_MFI_WAIT;cp_mfi_control_step(&bridge,1);t=bridge.job.token;cp_mfi_control_step(&bridge,2);if(starts==2&&!bridge.started&&control.job_taken&&bridge.job.token==t&&!bridge.submitted)bits|=4;
 seed();message(0xaa00);if(!cp_mfi_control_step(&bridge,1)&&takes==1&&bridge.completed==1&&control.auth==CP_CTRL_CERT_QUEUED&&!bridge.job.kind&&!bridge.ready&&!bridge.response[1])bits|=8;
 seed();message(0xaa00);message(0x1d00);r=cp_mfi_control_step(&bridge,1);cp_mfi_control_step(&bridge,2);if(r==CP_CSM_WAIT&&bridge.ready&&starts==1&&takes==1){cp_control_sent(&control,23,control.output_token);if(!cp_mfi_control_step(&bridge,3)&&control.auth==CP_CTRL_CERT_QUEUED&&starts==1&&takes==1)bits|=16;}
 seed();control.auth=CP_CTRL_CERT_SENT;for(i=0;i<8;i++)challenge[i]=(uint8_t)i;cp_csm_begin(&packet,0xaa02);cp_csm_add(&packet,0,challenge,8);cp_control_message(&control,23,packet.data,packet.bytes,0);packet.data[10]=99;if(!cp_mfi_control_step(&bridge,1)&&challenge_bytes==8){for(i=0;i<8&&challenge[i]==i;i++);if(i==8)bits|=32;}
 seed();message(0xaa00);message(0xaa04);if(cp_mfi_control_step(&bridge,1)==CP_CSM_DEAD&&!bridge.active&&!starts&&!client.bound&&!control.active)bits|=64;
 seed();message(0xaa00);step_mode=CP_MFI_IO;if(cp_mfi_control_step(&bridge,1)==CP_CSM_DEAD&&!bridge.active&&bridge.last_mfi==CP_MFI_IO&&!control.active&&!control.job.kind&&!client.bound)bits|=128;
 seed();control.epoch=24;if(cp_mfi_control_step(&bridge,1)==CP_CSM_STALE&&control.active&&!client.bound&&stops==1)bits|=256;
 seed();client.epoch=24;if(cp_mfi_control_step(&bridge,1)==CP_CSM_STALE&&client.bound&&!control.active&&!stops)bits|=512;
 seed();message(0xaa00);start_mode=CP_MFI_WAIT;cp_mfi_control_step(&bridge,1);if(cp_mfi_control_step(&bridge,10000)==CP_CSM_DEAD&&!bridge.active&&!client.bound)bits|=1024;
 seed();message(0xaa00);take_mode=CP_MFI_IO;if(cp_mfi_control_step(&bridge,1)==CP_CSM_DEAD&&!control.output_token&&!control.active&&!bridge.ready)bits|=2048;
 seed();message(0xaa00);step_mode=CP_MFI_WAIT;cp_mfi_control_step(&bridge,1);control.job.token++;if(cp_mfi_control_step(&bridge,2)==CP_CSM_STALE&&!bridge.active&&!control.output_token)bits|=4096;
 seed();message(0xaa00);step_mode=CP_MFI_WAIT;cp_mfi_control_step(&bridge,1);bridge.response[1]=99;cp_mfi_control_stop(&bridge);for(i=0;i<sizeof bridge.response&&bridge.response[i]==0;i++);if(!bridge.active&&!bridge.control&&!bridge.client&&!bridge.job.kind&&i==sizeof bridge.response)bits|=8192;
 seed();cp_mfi_control_stop(&bridge);csm_zero(&bridge,sizeof bridge);control.active=1;client.bound=1;client.state=CP_MFI_CONNECTING;if(cp_mfi_control_start(&bridge,&control,&client,23)==CP_CSM_INVALID&&!bridge.active)bits|=16384;
 seed();message(0xaa00);control.job.kind=3;if(cp_mfi_control_step(&bridge,1)==CP_CSM_INVALID&&!starts&&!bridge.active)bits|=32768;
 return bits;
}
