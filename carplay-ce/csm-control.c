/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#include "csm-control.h"
static void ctrl_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void ctrl_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static uint32_t ctrl_valid(CP_CONTROL*c,uint32_t epoch){if(!c)return CP_CSM_INVALID;if(c->epoch!=epoch)return CP_CSM_STALE;if(!c->active)return CP_CSM_DEAD;return 0;}
static uint32_t ctrl_token(CP_CONTROL*c){if(!++c->next_token)++c->next_token;return c->next_token;}
static void ctrl_fail(CP_CONTROL*c,uint32_t error){c->auth=CP_CTRL_AUTH_FAILED;c->error=error;c->output_token=c->output_kind=c->job_taken=0;ctrl_zero(&c->job,sizeof c->job);ctrl_zero(&c->output,sizeof c->output);}
void cp_control_stop(CP_CONTROL*c){if(!c)return;ctrl_fail(c,CP_CSM_DEAD);c->active=0;c->identification=CP_CTRL_ID_NONE;}
uint32_t cp_control_init(CP_CONTROL*c,const CP_CSM_IDENTITY*i,uint32_t epoch){CP_CSM_IDENTITY saved;uint32_t r,sequence;if(!c||!i||!epoch)return CP_CSM_INVALID;if(c->active)return CP_CSM_WAIT;sequence=c->next_token;ctrl_copy(&saved,i,sizeof saved);ctrl_zero(c,sizeof *c);c->next_token=sequence;
 r=cp_csm_identification(&c->output,&saved);if(r){ctrl_zero(c,sizeof *c);c->next_token=sequence;return r;}ctrl_zero(&c->output,sizeof c->output);ctrl_copy(&c->identity,&saved,sizeof saved);c->epoch=epoch;c->active=1;return 0;
}
uint32_t cp_control_tick(CP_CONTROL*c,uint32_t epoch,uint32_t now){uint32_t r=ctrl_valid(c,epoch);if(r)return r;if(c->auth==CP_CTRL_AUTH_FAILED)return CP_CSM_DEAD;if(c->job.kind&&(int32_t)(now-c->deadline)>=0){ctrl_fail(c,CP_CSM_DEAD);return CP_CSM_DEAD;}return 0;}
static uint32_t ctrl_job(CP_CONTROL*c,uint32_t kind,const uint8_t*p,uint32_t n,uint32_t now){ctrl_zero(&c->job,sizeof c->job);c->job.epoch=c->epoch;c->job.token=ctrl_token(c);c->job.kind=kind;c->job.bytes=n;ctrl_copy(c->job.challenge,p,n);c->job_taken=0;c->deadline=now+10000;c->auth=kind==CP_CTRL_CERTIFICATE?CP_CTRL_CERT_PENDING:CP_CTRL_SIGN_PENDING;return 0;}
uint32_t cp_control_message(CP_CONTROL*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){CP_CSM_VIEW v;const CP_CSM_PARAM*param;uint32_t r,k,count=0,flags=0;r=cp_control_tick(c,epoch,now);if(r)return r;r=cp_csm_parse(p,n,&v);if(r)return r;
 if(v.id==0xaa04){if(v.count)return CP_CSM_INVALID;ctrl_fail(c,CP_CSM_DEAD);return 0;}
 if(c->auth==CP_CTRL_AUTH_FAILED)return CP_CSM_DEAD;
 switch(v.id){
 case 0x1d00:
  if(v.count)return CP_CSM_INVALID;if(c->output_token)return CP_CSM_WAIT;r=cp_csm_identification(&c->output,&c->identity);if(r)return r;c->output_token=ctrl_token(c);c->output_kind=1;c->identification=CP_CTRL_ID_QUEUED;return 0;
 case 0x1d02:
  if(v.count||c->identification!=CP_CTRL_ID_SENT)return CP_CSM_INVALID;c->identification=CP_CTRL_ID_ACCEPTED;return 0;
 case 0x1d03:
  if(c->identification!=CP_CTRL_ID_SENT)return CP_CSM_INVALID;
  for(k=0;k<v.count;k++){if(v.params[k].bytes)return CP_CSM_INVALID;if(v.params[k].id<32)flags|=1u<<v.params[k].id;}
  c->rejected_fields=flags;c->identification=CP_CTRL_ID_REJECTED;return 0;
 case 0xaa00:
  if(v.count)return CP_CSM_INVALID;if(c->output_token||c->job.kind)return CP_CSM_WAIT;return ctrl_job(c,CP_CTRL_CERTIFICATE,0,0,now);
 case 0xaa02:
  param=cp_csm_find(&v,0);for(k=0;k<v.count;k++)if(v.params[k].id==0)count++;
  if(!param||count!=1||!param->bytes||param->bytes>128)return CP_CSM_INVALID;
  if(c->output_token||c->job.kind)return CP_CSM_WAIT;if(c->auth!=CP_CTRL_CERT_SENT)return CP_CSM_INVALID;
  return ctrl_job(c,CP_CTRL_SIGNATURE,p+param->offset,param->bytes,now);
 case 0xaa05:
  if(v.count||c->auth!=CP_CTRL_SIGN_SENT)return CP_CSM_INVALID;c->auth=CP_CTRL_AUTH_OK;return 0;
 default:c->unknown_messages++;return 0;
 }
}
uint32_t cp_control_request(CP_CONTROL*c,CP_CTRL_JOB*out){if(!c||!out)return CP_CSM_INVALID;if(!c->active)return CP_CSM_DEAD;if(!c->job.kind||c->job_taken)return CP_CSM_WAIT;ctrl_copy(out,&c->job,sizeof *out);c->job_taken=1;return 0;}
uint32_t cp_control_complete(CP_CONTROL*c,uint32_t epoch,uint32_t token,const uint8_t*p,uint32_t n,uint32_t now){uint32_t r=cp_control_tick(c,epoch,now);if(r)return r;if(!c->job.kind||!c->job_taken||token!=c->job.token)return CP_CSM_STALE;if(c->output_token)return CP_CSM_WAIT;if(!p||!n)return CP_CSM_INVALID;if(n>CP_CSM_MAX-10)return CP_CSM_LIMIT;
 r=cp_csm_begin(&c->output,c->job.kind==CP_CTRL_CERTIFICATE?0xaa01:0xaa03);if(r)return r;r=cp_csm_add(&c->output,0,p,n);if(r)return r;
 c->output_kind=c->job.kind==CP_CTRL_CERTIFICATE?2:3;c->auth=c->job.kind==CP_CTRL_CERTIFICATE?CP_CTRL_CERT_QUEUED:CP_CTRL_SIGN_QUEUED;c->output_token=ctrl_token(c);ctrl_zero(&c->job,sizeof c->job);c->job_taken=0;return 0;
}
uint32_t cp_control_provider_failed(CP_CONTROL*c,uint32_t epoch,uint32_t token,uint32_t now){uint32_t r=cp_control_tick(c,epoch,now);if(r)return r;if(!c->job.kind||token!=c->job.token)return CP_CSM_STALE;ctrl_fail(c,CP_CSM_DEAD);return 0;}
uint32_t cp_control_output(CP_CONTROL*c,uint8_t*out,uint32_t cap,uint32_t*n,uint32_t*token){if(!c||!out||!n||!token)return CP_CSM_INVALID;*n=*token=0;if(!c->active)return CP_CSM_DEAD;if(!c->output_token)return CP_CSM_WAIT;if(c->output.error)return c->output.error;if(cap<c->output.bytes)return CP_CSM_LIMIT;ctrl_copy(out,c->output.data,c->output.bytes);*n=c->output.bytes;*token=c->output_token;return 0;}
uint32_t cp_control_sent(CP_CONTROL*c,uint32_t epoch,uint32_t token){uint32_t r=ctrl_valid(c,epoch);if(r)return r;if(!c->output_token||token!=c->output_token)return CP_CSM_STALE;
 if(c->output_kind==1)c->identification=CP_CTRL_ID_SENT;else if(c->output_kind==2)c->auth=CP_CTRL_CERT_SENT;else if(c->output_kind==3)c->auth=CP_CTRL_SIGN_SENT;
 c->output_token=c->output_kind=0;ctrl_zero(&c->output,sizeof c->output);return 0;
}
