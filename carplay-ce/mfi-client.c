/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Bounded nonblocking port of the NcmCoprocessor/mfid exchange protocol. */
#include "mfi-client.h"
static void mfi_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void mfi_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static void mfi_close(CP_MFI_CLIENT*c){if(c->opened&&c->transport.close)c->transport.close(c->transport.context);c->opened=0;}
static void mfi_erase(CP_MFI_CLIENT*c){mfi_zero(c->request,sizeof c->request);mfi_zero(c->header,sizeof c->header);mfi_zero(c->response,sizeof c->response);c->request_bytes=c->request_offset=c->header_bytes=c->response_bytes=c->response_offset=0;}
static uint32_t mfi_fail(CP_MFI_CLIENT*c,uint32_t r){mfi_close(c);mfi_erase(c);c->state=CP_MFI_FAILED;c->error=r;return r;}
void cp_mfi_stop(CP_MFI_CLIENT*c){if(!c)return;mfi_close(c);mfi_erase(c);mfi_zero(&c->transport,sizeof c->transport);c->bound=0;c->state=CP_MFI_STOPPED;c->token=c->operation=0;}
uint32_t cp_mfi_bind(CP_MFI_CLIENT*c,const CP_MFI_TRANSPORT*t,uint32_t epoch){uint32_t previous;
 if(!c||!t||!epoch||!t->open||!t->state||!t->write||!t->read||!t->close)return CP_MFI_INVALID;if(c->bound||c->opened)return CP_MFI_WAIT;
 previous=c->epoch==epoch?c->last_token:0;mfi_zero(c,sizeof *c);mfi_copy(&c->transport,t,sizeof *t);c->epoch=epoch;c->last_token=previous;c->bound=1;return 0;
}
uint32_t cp_mfi_start(CP_MFI_CLIENT*c,uint32_t epoch,uint32_t token,uint32_t op,const uint8_t*p,uint32_t n,uint32_t now){uint32_t r;
 if(!c||!c->bound)return CP_MFI_INVALID;if(c->epoch!=epoch)return CP_MFI_STALE;if(c->state==CP_MFI_FAILED)return c->error;if(c->state!=CP_MFI_IDLE)return CP_MFI_WAIT;
 if(!token||token==c->last_token||op<1||op>3||(op==CP_MFI_SIGN?(!p||!n||n>128):n!=0))return CP_MFI_INVALID;
 r=c->transport.open(c->transport.context);if(r==CP_MFI_WAIT)return r;if(r)return mfi_fail(c,r);c->opened=1;c->state=CP_MFI_CONNECTING;c->deadline=now+5000;c->token=c->last_token=token;c->operation=op;c->error=c->remote_status=c->sent_bytes=c->received_bytes=0;
 c->request[0]=(uint8_t)op;c->request_bytes=1;if(op==CP_MFI_SIGN){c->request[1]=(uint8_t)(n>>8);c->request[2]=(uint8_t)n;mfi_copy(c->request+3,p,n);c->request_bytes=n+3;}return 0;
}
uint32_t cp_mfi_step(CP_MFI_CLIENT*c,uint32_t epoch,uint32_t now){uint32_t r,n,k,remaining;
 if(!c||!c->bound)return CP_MFI_INVALID;if(c->epoch!=epoch)return CP_MFI_STALE;if(c->state==CP_MFI_FAILED)return c->error;if(c->state==CP_MFI_IDLE)return CP_MFI_WAIT;if(c->state==CP_MFI_DONE)return 0;
 if((int32_t)(now-c->deadline)>=0)return mfi_fail(c,CP_MFI_TIMEOUT);
 for(k=0;k<4;k++){
  if(c->state==CP_MFI_CONNECTING){r=c->transport.state(c->transport.context);if(r==CP_MFI_WAIT)return r;if(r)return mfi_fail(c,r);c->state=CP_MFI_WRITING;continue;}
  if(c->state==CP_MFI_WRITING){remaining=c->request_bytes-c->request_offset;n=0;r=c->transport.write(c->transport.context,c->request+c->request_offset,remaining,&n);if(n>remaining)return mfi_fail(c,CP_MFI_INVALID);if(r!=CP_MFI_OK&&r!=CP_MFI_WAIT)return mfi_fail(c,r);c->request_offset+=n;c->sent_bytes+=n;
   if(c->request_offset<c->request_bytes)return CP_MFI_WAIT;mfi_zero(c->request,sizeof c->request);c->state=CP_MFI_HEADER;continue;}
  if(c->state==CP_MFI_HEADER){remaining=3-c->header_bytes;n=0;r=c->transport.read(c->transport.context,c->header+c->header_bytes,remaining,&n);if(n>remaining)return mfi_fail(c,CP_MFI_INVALID);if(r!=CP_MFI_OK&&r!=CP_MFI_WAIT)return mfi_fail(c,r);c->header_bytes+=n;c->received_bytes+=n;if(c->header_bytes<3)return CP_MFI_WAIT;
   c->remote_status=c->header[0];if(c->remote_status==1)return mfi_fail(c,CP_MFI_REMOTE);if(c->remote_status)return mfi_fail(c,CP_MFI_INVALID);
   c->response_bytes=((uint32_t)c->header[1]<<8)|c->header[2];if(!c->response_bytes||(c->operation==CP_MFI_PROTOCOL&&c->response_bytes!=1))return mfi_fail(c,CP_MFI_INVALID);if(c->response_bytes>CP_MFI_MAX)return mfi_fail(c,CP_MFI_LIMIT);c->state=CP_MFI_BODY;continue;}
  if(c->state==CP_MFI_BODY){remaining=c->response_bytes-c->response_offset;n=0;r=c->transport.read(c->transport.context,c->response+c->response_offset,remaining,&n);if(n>remaining)return mfi_fail(c,CP_MFI_INVALID);if(r!=CP_MFI_OK&&r!=CP_MFI_WAIT)return mfi_fail(c,r);c->response_offset+=n;c->received_bytes+=n;if(c->response_offset<c->response_bytes)return CP_MFI_WAIT;
   if(c->operation==CP_MFI_PROTOCOL&&c->response[0]!=2&&c->response[0]!=3)return mfi_fail(c,CP_MFI_INVALID);mfi_close(c);c->state=CP_MFI_DONE;return 0;}
  return mfi_fail(c,CP_MFI_INVALID);
 }
 return CP_MFI_WAIT;
}
uint32_t cp_mfi_take(CP_MFI_CLIENT*c,uint32_t epoch,uint32_t token,uint8_t*out,uint32_t cap,uint32_t*n){if(!c||!out||!n)return CP_MFI_INVALID;*n=0;if(c->epoch!=epoch||c->token!=token)return CP_MFI_STALE;if(c->state==CP_MFI_FAILED)return c->error;if(c->state!=CP_MFI_DONE)return CP_MFI_WAIT;if(cap<c->response_bytes)return CP_MFI_LIMIT;
 mfi_copy(out,c->response,c->response_bytes);*n=c->response_bytes;mfi_erase(c);c->state=CP_MFI_IDLE;c->token=c->operation=0;return 0;
}
