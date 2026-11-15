/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI stack/control.rs by Lasse Heitgres. Serialized bounded owner. */
#include "control-channel.h"
static void channel_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;uint32_t i;for(i=0;i<n;i++)a[i]=b[i];}
void cp_channel_stop(CP_CONTROL_CHANNEL*c){uint32_t next,pair,cipher,setup;if(!c)return;if(c->media&&c->media->stop)c->media->stop(c->media_user);next=c->next_token;pair=c->pair.next_token;cipher=c->cipher.next_token;setup=c->setup.next_token;cp_crypto_wipe(c,sizeof(*c));c->next_token=next;c->pair.next_token=pair;c->cipher.next_token=cipher;c->setup.next_token=setup;}
static uint32_t channel_fail(CP_CONTROL_CHANNEL*c,uint32_t r){cp_channel_stop(c);c->error=r;return r;}
static int channel_current(CP_CONTROL_CHANNEL*c,uint32_t epoch){return c&&epoch&&c->active&&c->epoch==epoch;}
static uint32_t channel_cipher_error(CP_CONTROL_CHANNEL*c,uint32_t r){return channel_fail(c,r==CP_CIPHER_AUTH?CP_CHANNEL_AUTH:r==CP_CIPHER_TIMEOUT?CP_CHANNEL_TIMEOUT:r==CP_CIPHER_LIMIT?CP_CHANNEL_LIMIT:CP_CHANNEL_INVALID);}
uint32_t cp_channel_begin(CP_CONTROL_CHANNEL*c,uint32_t epoch,const CP_CHANNEL_CONFIG*cfg){if(!c||!epoch||!cfg||!cfg->info||c->active)return CP_CHANNEL_INVALID;cp_channel_stop(c);
 if(c->next_token==0xffffffffu)return channel_fail(c,CP_CHANNEL_LIMIT);if(cfg->identity&&(!cfg->identity->id_bytes||cfg->identity->id_bytes>96))return channel_fail(c,CP_CHANNEL_INVALID);
 channel_copy(&c->info,cfg->info,sizeof c->info);if(cp_receiver_info(&c->info_build,&c->info))return channel_fail(c,CP_CHANNEL_INVALID);cp_crypto_wipe(&c->info_build,sizeof c->info_build);
 if(cfg->identity){channel_copy(&c->identity,cfg->identity,sizeof c->identity);c->has_identity=1;}c->random=cfg->random;c->lookup=cfg->lookup;c->user=cfg->user;c->epoch=epoch;c->active=1;
 if(cp_rtsp_begin(&c->stream,epoch))return channel_fail(c,CP_CHANNEL_INVALID);return 0;
}
uint32_t cp_channel_media_bind(CP_CONTROL_CHANNEL*c,const CP_CHANNEL_MEDIA*ops,void*user){if(!c||!c->active||!ops||!ops->prepare||!ops->commit||!ops->teardown||!ops->stop||c->media||c->stream.bytes||c->response.bytes||c->pair.epoch||c->setup.epoch||c->encrypted||c->input_closed)return CP_CHANNEL_INVALID;c->media=ops;c->media_user=user;return 0;}
uint32_t cp_channel_info_bind(CP_CONTROL_CHANNEL*c,CP_CHANNEL_INFO_ENCODE encode,void*user){if(!c||!c->active||!encode||c->info_encode||c->requests||c->responses||c->stream.bytes||c->response.bytes||c->pair.epoch||c->setup.epoch||c->encrypted||c->input_closed)return CP_CHANNEL_INVALID;c->info_encode=encode;c->info_user=user;return 0;}
static uint32_t channel_enroll(CP_CONTROL_CHANNEL*c,uint32_t epoch,const CP_SETUP_CONFIG*cfg,uint32_t now){uint32_t i,different=0,r;
 if(!channel_current(c,epoch))return CP_CHANNEL_STALE;
 if(!cfg||!cfg->identity||!c->has_identity||c->encrypted||c->input_closed||c->pair.epoch||c->setup.epoch||c->enrollment_opened||c->response.bytes)return CP_CHANNEL_INVALID;
 if(cfg->identity->id_bytes!=c->identity.id_bytes)return CP_CHANNEL_INVALID;
 for(i=0;i<c->identity.id_bytes;i++)different|=cfg->identity->id[i]^c->identity.id[i];for(i=0;i<32;i++)different|=cfg->identity->seed[i]^c->identity.seed[i];if(different)return CP_CHANNEL_INVALID;
 r=cp_setup_begin(&c->setup,epoch,cfg,now);if(r)return r==CP_PS_LIMIT?CP_CHANNEL_LIMIT:CP_CHANNEL_INVALID;c->enrollment_opened=1;return 0;
}
uint32_t cp_channel_enroll(CP_CONTROL_CHANNEL*c,uint32_t epoch,const CP_SETUP_CONFIG*cfg,uint32_t now){if(!channel_current(c,epoch))return CP_CHANNEL_STALE;if(c->stream.bytes||c->enroll_gate)return CP_CHANNEL_INVALID;return channel_enroll(c,epoch,cfg,now);}
uint32_t cp_channel_enroll_gate(CP_CONTROL_CHANNEL*c,uint32_t epoch,CP_CHANNEL_ENROLL_GATE gate,void*user){if(!channel_current(c,epoch))return CP_CHANNEL_STALE;if(!gate||c->enroll_gate||c->stream.bytes||c->response.bytes||c->pair.epoch||c->setup.epoch||c->encrypted||c->input_closed||c->enrollment_opened)return CP_CHANNEL_INVALID;c->enroll_gate=gate;c->enroll_user=user;return 0;}
uint32_t cp_channel_tick(CP_CONTROL_CHANNEL*c,uint32_t now){uint32_t r;if(!c||!c->active)return c&&c->error?c->error:CP_CHANNEL_INVALID;
 if(c->response.bytes&&(int32_t)(now-c->deadline)>=0)return channel_fail(c,CP_CHANNEL_TIMEOUT);
 r=cp_rtsp_tick(&c->stream,c->epoch,now);if(r)return channel_fail(c,r==CP_RTSP_DEAD?CP_CHANNEL_TIMEOUT:CP_CHANNEL_INVALID);
 if(c->pair.epoch){r=cp_pair_verify_tick(&c->pair,now);if(r)return channel_fail(c,r==CP_PV_TIMEOUT?CP_CHANNEL_TIMEOUT:CP_CHANNEL_AUTH);}
 if(c->setup.epoch){r=cp_setup_tick(&c->setup,now);if(r)return channel_fail(c,r==CP_PS_TIMEOUT?CP_CHANNEL_TIMEOUT:CP_CHANNEL_AUTH);}
 if(c->encrypted){r=cp_cipher_tick(&c->cipher,now);if(r)return channel_cipher_error(c,r);}return 0;
}
static int channel_equal(const uint8_t*p,uint32_t n,const char*s,int fold){uint32_t i,a,b;for(i=0;i<n;i++){if(!s[i])return 0;a=p[i];b=(uint8_t)s[i];if(fold){if(a>='A'&&a<='Z')a+=32;if(b>='A'&&b<='Z')b+=32;}if(a!=b)return 0;}return !s[n];}
static int channel_path(const uint8_t*p,CP_RTSP_SPAN v,const char*s,uint32_t n){return v.bytes>=n&&channel_equal(p+v.offset+v.bytes-n,n,s,1);}
static uint32_t channel_dispatch(CP_CONTROL_CHANNEL*c,uint32_t now){const uint8_t*p=c->stream.data,*body=0;uint32_t r,status=c->encrypted?500:470,bytes=0,fields=0;CP_RTSP_VIEW v=c->stream.view;const CP_RTSP_FIELD*f=0;
 static const CP_RTSP_FIELD plist={"Content-Type","application/x-apple-binary-plist",sizeof "Content-Type",sizeof "application/x-apple-binary-plist"};
 static const CP_RTSP_FIELD pairing={"Content-Type","application/pairing+tlv8",sizeof "Content-Type",sizeof "application/pairing+tlv8"};
 if(c->next_token==0xffffffffu)return channel_fail(c,CP_CHANNEL_LIMIT);
 if(channel_equal(p+v.method.offset,v.method.bytes,"OPTIONS",0))status=200;
 else if(channel_path(p,v.path,"/pair-verify",12)){
  if(c->encrypted||c->setup.epoch||!channel_equal(p+v.method.offset,v.method.bytes,"POST",0))status=400;
  else if(!c->has_identity||!c->random||!c->lookup)status=500;
  else{
   if(!c->pair.epoch&&cp_pair_verify_begin(&c->pair,c->epoch,now))return channel_fail(c,CP_CHANNEL_AUTH);
   r=cp_pair_verify_handle(&c->pair,c->epoch,p+v.body.offset,v.body.bytes,&c->identity,c->random,c->lookup,c->user,now);if(r)return channel_fail(c,r==CP_PV_TIMEOUT?CP_CHANNEL_TIMEOUT:CP_CHANNEL_AUTH);
   r=cp_pair_verify_output(&c->pair,c->epoch,&body,&bytes,&c->pair_token,now);if(r)return channel_fail(c,CP_CHANNEL_AUTH);
   status=200;f=&pairing;fields=1;c->close_after_response=c->pair.state==CP_PV_FAILED;
  }
 }else if(channel_path(p,v.path,"/pair-setup",11)){
  if(c->encrypted||c->pair.epoch||!channel_equal(p+v.method.offset,v.method.bytes,"POST",0))status=400;
  else{
   if(!c->setup.epoch&&c->enroll_gate&&!c->enrollment_opened){CP_SETUP_CONFIG cfg;cp_crypto_wipe(&cfg,sizeof cfg);r=c->enroll_gate(c->enroll_user,c->epoch,now,&cfg);if(!r)r=channel_enroll(c,c->epoch,&cfg,now);cp_crypto_wipe(&cfg,sizeof cfg);if(r){status=470;goto setup_done;}}
   if(!c->setup.epoch){status=c->enroll_gate?470:500;goto setup_done;}
   r=cp_setup_handle(&c->setup,c->epoch,p+v.body.offset,v.body.bytes,now);if(r)return channel_fail(c,r==CP_PS_TIMEOUT?CP_CHANNEL_TIMEOUT:r==CP_PS_LIMIT?CP_CHANNEL_LIMIT:CP_CHANNEL_AUTH);
   r=cp_setup_output(&c->setup,c->epoch,&body,&bytes,&c->setup_token,now);if(r)return channel_fail(c,CP_CHANNEL_AUTH);
   status=200;f=&pairing;fields=1;c->close_after_response=c->setup.state==CP_PS_FAILED;
setup_done:;
  }
 }else if(channel_path(p,v.path,"/info",5)){
  if(v.body.bytes||(!channel_equal(p+v.method.offset,v.method.bytes,"GET",0)&&!channel_equal(p+v.method.offset,v.method.bytes,"POST",0)))status=400;
  else if(c->info_encode?c->info_encode(&c->info_build,&c->info,c->info_user):cp_receiver_info(&c->info_build,&c->info))status=500;
  else{status=200;body=c->info_build.data;bytes=c->info_build.bytes;f=&plist;fields=1;}
 }else if(c->encrypted&&c->media&&(channel_equal(p+v.method.offset,v.method.bytes,"SETUP",0)||(c->media->record&&channel_equal(p+v.method.offset,v.method.bytes,"RECORD",0)))){
  uint32_t cookie=0,is_record=channel_equal(p+v.method.offset,v.method.bytes,"RECORD",0);
  status=(is_record?c->media->record:c->media->prepare)(c->media_user,c->epoch,p+v.body.offset,v.body.bytes,now,&body,&bytes,&cookie);
  if(status==200){if(!cookie||(!is_record&&(!body||!bytes))||(bytes&&!body)||bytes>CP_RTSP_BODY_MAX)return channel_fail(c,CP_CHANNEL_INVALID);c->media_token=cookie;if(bytes){f=&plist;fields=1;}}
  else{if(status!=400&&status!=470&&status!=500)status=500;body=0;bytes=0;}
 }else if(channel_equal(p+v.method.offset,v.method.bytes,"TEARDOWN",0)&&c->encrypted&&c->media){status=c->media->teardown(c->media_user,c->epoch,p+v.body.offset,v.body.bytes,now);if(status!=200&&status!=400&&status!=470&&status!=500)status=500;
 }else if(channel_path(p,v.path,"/auth-setup",11))status=500;
 r=cp_rtsp_response(&c->response,p,v.bytes,status,f,fields,body,bytes);cp_crypto_wipe(&c->info_build,sizeof c->info_build);if(r)return channel_fail(c,r==CP_RTSP_LIMIT?CP_CHANNEL_LIMIT:CP_CHANNEL_INVALID);
 c->token=++c->next_token;c->deadline=now+10000;c->requests++;return 0;
}
static uint32_t channel_pump(CP_CONTROL_CHANNEL*c,uint32_t now){const uint8_t*p;uint32_t n,token,used,r;
 if(c->response.bytes)return CP_CHANNEL_WAIT;if(!c->encrypted||!c->cipher.rx_ready)return CP_CHANNEL_WAIT;
 r=cp_cipher_plain(&c->cipher,c->epoch,&p,&n,&token,now);if(r)return channel_cipher_error(c,r);if(c->plain_offset>n)return channel_fail(c,CP_CHANNEL_INVALID);
 r=cp_rtsp_feed(&c->stream,c->epoch,p+c->plain_offset,n-c->plain_offset,now,&used);c->plain_offset+=used;if(r!=CP_RTSP_OK&&r!=CP_RTSP_WAIT)return channel_fail(c,r==CP_RTSP_LIMIT?CP_CHANNEL_LIMIT:CP_CHANNEL_INVALID);
 if(c->plain_offset==n){r=cp_cipher_consume(&c->cipher,c->epoch,token,now);if(r)return channel_cipher_error(c,r);c->plain_offset=0;}
 if(c->stream.ready)return channel_dispatch(c,now);return CP_CHANNEL_WAIT;
}
static uint32_t channel_end(CP_CONTROL_CHANNEL*c){if(!c->input_closed||c->response.bytes||c->cipher.rx_ready)return CP_CHANNEL_WAIT;if(c->stream.bytes)return channel_fail(c,CP_CHANNEL_INVALID);return channel_fail(c,CP_CHANNEL_CLOSED);}
uint32_t cp_channel_feed(CP_CONTROL_CHANNEL*c,uint32_t epoch,const uint8_t*p,uint32_t bytes,uint32_t*consumed,uint32_t now){uint32_t r,used,pass;if(consumed)*consumed=0;if(!channel_current(c,epoch))return CP_CHANNEL_STALE;if(!consumed||(!p&&bytes))return channel_fail(c,CP_CHANNEL_INVALID);r=cp_channel_tick(c,now);if(r)return r;if(c->response.bytes)return CP_CHANNEL_WAIT;if(c->input_closed&&bytes)return channel_fail(c,CP_CHANNEL_INVALID);
 r=channel_pump(c,now);if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT)return r;if(c->response.bytes)return 0;if(c->input_closed)return channel_end(c);
 if(!c->encrypted){r=cp_rtsp_feed(&c->stream,epoch,p,bytes,now,consumed);if(r!=CP_RTSP_OK&&r!=CP_RTSP_WAIT)return channel_fail(c,r==CP_RTSP_LIMIT?CP_CHANNEL_LIMIT:CP_CHANNEL_INVALID);return c->stream.ready?channel_dispatch(c,now):CP_CHANNEL_WAIT;}
 for(pass=0;pass<4&&*consumed<bytes;pass++){
  r=cp_cipher_feed(&c->cipher,epoch,p+*consumed,bytes-*consumed,&used,now);*consumed+=used;if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_WAIT)return channel_cipher_error(c,r);
  r=channel_pump(c,now);if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT)return r;if(c->response.bytes)return 0;if(!used)break;
 }return CP_CHANNEL_WAIT;
}
uint32_t cp_channel_output(CP_CONTROL_CHANNEL*c,uint32_t epoch,const uint8_t**p,uint32_t*n,uint32_t*token,uint32_t now){uint32_t r,chunk,ct;if(p)*p=0;if(n)*n=0;if(token)*token=0;if(!channel_current(c,epoch))return CP_CHANNEL_STALE;if(!p||!n||!token)return CP_CHANNEL_INVALID;r=cp_channel_tick(c,now);if(r)return r;if(!c->response.bytes)return CP_CHANNEL_WAIT;
 if(!c->encrypted){*p=c->response.data+c->response_offset;*n=c->response.bytes-c->response_offset;}
 else{if(!c->cipher.tx_bytes){chunk=c->response.bytes-c->response_offset;if(chunk>CP_CIPHER_TX_MAX)chunk=CP_CIPHER_TX_MAX;r=cp_cipher_seal(&c->cipher,epoch,c->response.data+c->response_offset,chunk,now);if(r)return channel_cipher_error(c,r);c->pending_plain=chunk;}
  r=cp_cipher_output(&c->cipher,epoch,p,n,&ct,now);if(r)return channel_cipher_error(c,r);
 }*token=c->token;return 0;
}
uint32_t cp_channel_advance(CP_CONTROL_CHANNEL*c,uint32_t epoch,uint32_t token,uint32_t bytes,uint32_t now){uint32_t r;if(!channel_current(c,epoch))return CP_CHANNEL_STALE;r=cp_channel_tick(c,now);if(r)return r;if(!c->response.bytes||!token||token!=c->token)return CP_CHANNEL_STALE;
 if(c->encrypted){if(!c->cipher.tx_bytes)return CP_CHANNEL_STALE;r=cp_cipher_advance(&c->cipher,epoch,c->cipher.tx_token,bytes,now);if(r==CP_CIPHER_INVALID||r==CP_CIPHER_STALE)return CP_CHANNEL_STALE;if(r)return channel_cipher_error(c,r);if(c->cipher.tx_bytes)return 0;c->response_offset+=c->pending_plain;c->pending_plain=0;}
 else{if(bytes>c->response.bytes-c->response_offset)return CP_CHANNEL_INVALID;c->response_offset+=bytes;}
 if(c->response_offset<c->response.bytes)return 0;
 cp_crypto_wipe(c->response.data,sizeof c->response.data);c->response.bytes=c->response.error=c->response_offset=c->token=c->deadline=0;c->responses++;if(cp_rtsp_consume(&c->stream,epoch))return channel_fail(c,CP_CHANNEL_INVALID);
 if(c->media_token){uint32_t cookie=c->media_token;c->media_token=0;if(!c->media||c->media->commit(c->media_user,epoch,cookie,now))return channel_fail(c,CP_CHANNEL_INVALID);}
 if(c->pair_token){r=cp_pair_verify_sent(&c->pair,epoch,c->pair_token,now);c->pair_token=0;if(r)return channel_fail(c,CP_CHANNEL_AUTH);if(c->pair.state==CP_PV_VERIFIED){r=cp_cipher_from_pair(&c->cipher,&c->pair,epoch);if(r)return channel_cipher_error(c,r);c->encrypted=1;c->upgrades++;}}
 if(c->setup_token){r=cp_setup_sent(&c->setup,epoch,c->setup_token,now);c->setup_token=0;if(r)return channel_fail(c,CP_CHANNEL_AUTH);if(c->setup.state==CP_PS_COMPLETE){cp_setup_stop(&c->setup);c->enrollments++;}}
 if(c->close_after_response)return channel_fail(c,CP_CHANNEL_CLOSED);r=channel_pump(c,now);if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT)return r;if(c->input_closed){r=channel_end(c);return r==CP_CHANNEL_WAIT?0:r;}return 0;
}
uint32_t cp_channel_eof(CP_CONTROL_CHANNEL*c,uint32_t epoch,uint32_t now){uint32_t r;if(!channel_current(c,epoch))return CP_CHANNEL_STALE;r=cp_channel_tick(c,now);if(r)return r;c->input_closed=1;if(c->encrypted){r=cp_cipher_eof(&c->cipher,epoch,now);if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_WAIT)return channel_cipher_error(c,r);}r=channel_pump(c,now);if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT)return r;return channel_end(c);}
