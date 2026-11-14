/* Synthetic credential bytes exercise state flow, not real Apple auth. */
#include "csm.c"
#include "csm-control.c"
#include "session-wire.c"
#include "session-control.c"
static CP_CONTROL auth;static CP_SESSION_CONTROL session;static CP_CSM_BUILD frame;
static CP_SESSION_ENDPOINT endpoint={"fe80::1234","AZERA-LAB","","1.0-lab",7000,17};
static CP_CSM_IDENTITY identity={"Azera","CE","Lab","TEST","1","1","en",1,1,0};
static uint8_t output[CP_CSM_MAX];static uint32_t bytes,token;
static uint32_t msg(uint32_t id){cp_csm_begin(&frame,id);return cp_control_message(&auth,23,frame.data,frame.bytes,10);}
static uint32_t committed(void){uint32_t r=cp_control_output(&auth,output,sizeof output,&bytes,&token);return r?r:cp_control_sent(&auth,23,token);}
static uint32_t ready(void){CP_CTRL_JOB job;uint8_t fixture=42;cp_control_stop(&auth);if(cp_control_init(&auth,&identity,23)||msg(0x1d00)||committed()||msg(0x1d02)||msg(0xaa00)||cp_control_request(&auth,&job)||cp_control_complete(&auth,23,job.token,&fixture,1,11)||committed())return 1;
 cp_csm_begin(&frame,0xaa02);cp_csm_add(&frame,0,&fixture,1);if(cp_control_message(&auth,23,frame.data,frame.bytes,12)||cp_control_request(&auth,&job)||cp_control_complete(&auth,23,job.token,&fixture,1,13)||committed()||msg(0xaa05))return 1;return 0;}
static uint32_t offer(uint32_t value){cp_session_wired_availability(&frame,value,0,0);return cp_session_control_message(&session,23,frame.data,frame.bytes);}
static uint32_t reset(void){cp_session_control_stop(&session);return ready()||cp_session_control_start(&session,&auth,23);}
uint32_t Run(void){uint32_t bits=0,t,sequence,i;CP_SESSION_WIRE view;
 cp_control_init(&auth,&identity,23);if(cp_session_control_start(&session,&auth,22)!=CP_CSM_INVALID||cp_session_control_start(&session,&auth,23)||cp_session_control_start(&session,&auth,23)!=CP_CSM_WAIT||offer(1)!=CP_CSM_WAIT)return bits;bits|=1;
 if(ready()||offer(1)||!session.offered||cp_session_control_prepare(&session,23,0)!=CP_CSM_INVALID||cp_session_control_prepare(&session,23,&endpoint))return bits;bits|=2;
 if(cp_session_control_output(&session,output,1,&bytes,&token)!=CP_CSM_LIMIT||bytes||token||session.leased)return bits;
 if(cp_session_control_sent(&session,23,session.token,17)!=CP_CSM_STALE)return bits;bits|=4;
 if(cp_session_control_output(&session,output,sizeof output,&bytes,&token)||!session.leased||cp_session_decode(output,bytes,&view)||view.id!=0x4301||view.port!=7000||view.ip_count[0]!=1||(view.present&0x30)!=0x30)return bits;t=token;bits|=8;
 if(cp_session_control_output(&session,output,sizeof output,&bytes,&token)||token!=t||cp_session_control_sent(&session,22,t,17)!=CP_CSM_STALE||cp_session_control_sent(&session,23,t+1,17)!=CP_CSM_STALE||cp_session_control_sent(&session,23,t,18)!=CP_CSM_STALE)return bits;bits|=16;
 if(cp_session_control_sent(&session,23,t,17)||!session.sent||session.queued||cp_session_control_output(&session,output,sizeof output,&bytes,&token)!=CP_CSM_WAIT||cp_session_control_prepare(&session,23,&endpoint)!=CP_CSM_WAIT||offer(1)||cp_session_control_prepare(&session,23,&endpoint)!=CP_CSM_WAIT)return bits;bits|=32;
 if(reset()||cp_session_control_prepare(&session,23,&endpoint)!=CP_CSM_WAIT||offer(0)||session.offered)return bits;
 cp_csm_begin(&frame,0x4301);if(cp_session_control_message(&session,23,frame.data,frame.bytes)!=CP_CSM_INVALID)return bits;bits|=64;
 if(offer(1)||cp_session_control_prepare(&session,23,&endpoint)||offer(0)||session.offered||session.queued)return bits;
 if(offer(1)||cp_session_control_prepare(&session,23,&endpoint)||cp_session_control_output(&session,output,sizeof output,&bytes,&token)||offer(0)!=CP_CSM_DEAD||session.active||session.control)return bits;bits|=128;
 if(reset()||offer(1)||cp_session_control_prepare(&session,23,&endpoint))return bits;auth.epoch=24;
 if(cp_session_control_output(&session,output,sizeof output,&bytes,&token)!=CP_CSM_STALE||session.control||session.active)return bits;bits|=256;
 if(reset()||offer(1)||cp_session_control_prepare(&session,23,&endpoint))return bits;cp_control_stop(&auth);
 if(cp_session_control_output(&session,output,sizeof output,&bytes,&token)!=CP_CSM_DEAD||session.active)return bits;bits|=512;
 if(reset()||offer(1)||cp_session_control_prepare(&session,23,&endpoint))return bits;auth.auth=CP_CTRL_AUTH_NONE;
 if(cp_session_control_output(&session,output,sizeof output,&bytes,&token)!=CP_CSM_DEAD||session.active)return bits;bits|=1024;
 if(reset()||offer(1)||cp_session_control_prepare(&session,23,&endpoint))return bits;sequence=session.next_token;cp_session_control_stop(&session);
 for(i=0;i<sizeof session.output;i++)if(((uint8_t*)&session.output)[i])return bits;
 if(session.control||session.token||session.generation||cp_session_control_start(&session,&auth,23)||offer(1)||cp_session_control_prepare(&session,23,&endpoint)||session.token<=sequence)return bits;bits|=2048;
 if(reset()||offer(1))return bits;endpoint.port=65536;if(cp_session_control_prepare(&session,23,&endpoint)!=CP_CSM_INVALID)return bits;endpoint.port=7000;endpoint.listener_generation=0;if(cp_session_control_prepare(&session,23,&endpoint)!=CP_CSM_INVALID)return bits;endpoint.listener_generation=17;
 for(i=0;i<sizeof endpoint.public_key;i++)endpoint.public_key[i]='x';if(cp_session_control_prepare(&session,23,&endpoint)!=CP_CSM_INVALID||session.queued||session.output.bytes)return bits;endpoint.public_key[0]=0;bits|=4096;
 session.next_token=0xffffffffu;if(cp_session_control_prepare(&session,23,&endpoint)!=CP_CSM_LIMIT||session.active)return bits;bits|=8192;
 return bits;
}
