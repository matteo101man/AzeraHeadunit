/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI stack/events.rs and session_keys.rs by Lasse Heitgres. */
#include "event-ip6.h"
static uint32_t event_same(const uint8_t*a,const uint8_t*b,uint32_t n){uint32_t i,d=0;for(i=0;i<n;i++)d|=a[i]^b[i];return !d;}
static uint32_t event_generation(const CP_EVENT_IP6*c){return c->config.lease&&*c->config.lease==c->generation;}
static uint32_t event_verified(const CP_CONTROL_CHANNEL*c,uint32_t epoch){return c&&epoch&&c->active&&c->epoch==epoch&&c->encrypted&&!c->input_closed&&c->pair.epoch==epoch&&c->pair.state==CP_PV_CLAIMED&&c->cipher.active&&c->cipher.epoch==epoch;}
static uint32_t event_release(CP_EVENT_IP6*c){uint32_t r;if(event_generation(c)){
 if(c->opened){r=cp_ip6_tcp_unlisten(c->config.listener);if(r)return CP_EVENT_WAIT;c->opened=0;}
 if(c->owned)cp_ip6_tcp_abort(c->config.slot);
 }c->opened=c->owned=c->closing=c->epoch=c->generation=c->committed=c->started=c->deadline=0;cp_crypto_wipe(&c->config,sizeof c->config);return CP_EVENT_CLOSED;}
void cp_event_ip6_stop(CP_EVENT_IP6*c){if(!c)return;c->active=0;c->control=0;c->closing=1;cp_cipher_stop(&c->cipher);cp_crypto_wipe(c->read_key,32);cp_crypto_wipe(c->write_key,32);cp_crypto_wipe(c->peer,16);cp_crypto_wipe(c->rx,sizeof c->rx);c->rx_bytes=c->rx_offset=0;event_release(c);}
static uint32_t event_fail(CP_EVENT_IP6*c,uint32_t r){cp_event_ip6_stop(c);c->error=r;return r;}
static uint32_t event_cipher_error(uint32_t r){return r==CP_CIPHER_AUTH?CP_EVENT_AUTH:r==CP_CIPHER_TIMEOUT?CP_EVENT_TIMEOUT:r==CP_CIPHER_LIMIT?CP_EVENT_LIMIT:CP_EVENT_INVALID;}
uint32_t cp_event_ip6_prepare(CP_EVENT_IP6*c,CP_CONTROL_CHANNEL*control,uint32_t epoch,const CP_EVENT_IP6_CONFIG*cfg,uint32_t now){uint32_t r;uint16_t port;uint8_t fingerprint[64];
 static const uint8_t salt[]="Events-Salt",read[]="Events-Read-Encryption-Key",write[]="Events-Write-Encryption-Key";
 if(!c||!cfg||!cfg->lease||!*cfg->lease||cfg->listener>=3||cfg->slot>=4||cfg->control_slot>=4||cfg->slot==cfg->control_slot||!cfg->port||cfg->port>65535||c->active||c->opened||c->owned||c->closing||c->control||c->config.lease||c->cipher.active)return CP_EVENT_INVALID;
 if(((uintptr_t)cfg->lease<(uintptr_t)c+sizeof(*c)&&(uintptr_t)c<(uintptr_t)cfg->lease+4)||((uintptr_t)control<(uintptr_t)c+sizeof(*c)&&(uintptr_t)c<(uintptr_t)control+sizeof(*control)))return CP_EVENT_INVALID;
 if(!event_verified(control,epoch))return CP_EVENT_AUTH;
 if(cp_crypto_sha512(fingerprint,control->pair.shared,32))return CP_EVENT_INVALID;
 r=event_same(fingerprint,c->fingerprint,64);if(c->used&&r){cp_crypto_wipe(fingerprint,64);return CP_EVENT_STALE;}
 {uint32_t i;for(i=0;i<64;i++)c->fingerprint[i]=fingerprint[i];}cp_crypto_wipe(fingerprint,64);c->used=1;
 c->control=control;c->config=*cfg;c->epoch=epoch;c->generation=*cfg->lease;c->active=1;c->committed=c->started=c->error=c->received=c->sent=c->records=c->accepted=0;c->deadline=now+10000;
 if(cp_crypto_hkdf32(c->read_key,control->pair.shared,32,salt,sizeof salt-1,read,sizeof read-1)||cp_crypto_hkdf32(c->write_key,control->pair.shared,32,salt,sizeof salt-1,write,sizeof write-1))return event_fail(c,CP_EVENT_INVALID);
 if(cp_ip6_tcp_peer(cfg->control_slot,c->peer,&port))return event_fail(c,CP_EVENT_INVALID);
 r=cp_ip6_tcp_listen(cfg->listener,(uint16_t)cfg->port,cfg->slot);if(r)return event_fail(c,CP_EVENT_INVALID);c->opened=c->owned=1;return 0;
}
uint32_t cp_event_ip6_commit(CP_EVENT_IP6*c,uint32_t epoch,uint32_t now){if(!c||!c->active)return CP_EVENT_INVALID;if(!event_generation(c)||!event_verified(c->control,c->epoch))return event_fail(c,CP_EVENT_STALE);if(!epoch||c->epoch!=epoch||c->committed)return CP_EVENT_STALE;if((int32_t)(now-c->deadline)>=0)return event_fail(c,CP_EVENT_TIMEOUT);c->committed=1;c->deadline=0;return 0;}
static uint32_t event_current(CP_EVENT_IP6*c){if(!c||!c->active)return 0;return event_generation(c)&&event_verified(c->control,c->epoch);}
uint32_t cp_event_ip6_step(CP_EVENT_IP6*c,uint32_t now){uint32_t state,r,n,used,token,pass;int32_t error;const uint8_t*p;uint8_t peer[16];uint16_t port;
 if(!c)return CP_EVENT_INVALID;if(c->closing)return event_release(c);if(!c->active)return c->error?c->error:CP_EVENT_CLOSED;if(!event_current(c))return event_fail(c,CP_EVENT_STALE);
 if(!c->committed){if((int32_t)(now-c->deadline)>=0)return event_fail(c,CP_EVENT_TIMEOUT);return CP_EVENT_WAIT;}
 if(!c->started){state=cp_ip6_tcp_state(c->config.slot,&error);if(state==CP_TCP_LISTENING)return CP_EVENT_WAIT;if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return event_fail(c,CP_EVENT_CLOSED);
  if(cp_ip6_tcp_peer(c->config.slot,peer,&port)||!event_same(peer,c->peer,16))return event_fail(c,CP_EVENT_AUTH);
  if(c->opened){if(cp_ip6_tcp_unlisten(c->config.listener))return CP_EVENT_WAIT;c->opened=0;}
  r=cp_cipher_begin(&c->cipher,c->epoch,c->read_key,c->write_key);cp_crypto_wipe(c->read_key,32);cp_crypto_wipe(c->write_key,32);if(r)return event_fail(c,event_cipher_error(r));c->started=1;c->accepted++;
 }
 r=cp_cipher_tick(&c->cipher,now);if(r)return event_fail(c,event_cipher_error(r));
 for(pass=0;pass<4;pass++){
  r=cp_cipher_output(&c->cipher,c->epoch,&p,&n,&token,now);
  if(!r){r=cp_ip6_tcp_write(c->config.slot,p,n,&used);if((r!=CP_IP6_OK&&r!=CP_IP6_WAIT)||used>n)return event_fail(c,CP_EVENT_CLOSED);if(!used)return CP_EVENT_WAIT;c->sent+=used;if(cp_cipher_advance(&c->cipher,c->epoch,token,used,now))return event_fail(c,CP_EVENT_INVALID);continue;}
  if(r!=CP_CIPHER_WAIT)return event_fail(c,event_cipher_error(r));
  if(c->cipher.rx_ready)return CP_EVENT_OK;
  if(c->rx_offset<c->rx_bytes){r=cp_cipher_feed(&c->cipher,c->epoch,c->rx+c->rx_offset,c->rx_bytes-c->rx_offset,&used,now);if(used>c->rx_bytes-c->rx_offset)return event_fail(c,CP_EVENT_INVALID);c->rx_offset+=used;
   if(c->rx_offset==c->rx_bytes){cp_crypto_wipe(c->rx,sizeof c->rx);c->rx_bytes=c->rx_offset=0;}if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_WAIT)return event_fail(c,event_cipher_error(r));if(!r)c->records++;continue;}
  r=cp_ip6_tcp_read(c->config.slot,c->rx,sizeof c->rx,&n);if((r!=CP_IP6_OK&&r!=CP_IP6_WAIT)||n>sizeof c->rx)return event_fail(c,CP_EVENT_CLOSED);if(n){c->rx_bytes=n;c->received+=n;continue;}
  state=cp_ip6_tcp_state(c->config.slot,&error);if(state==CP_TCP_EOF){r=cp_cipher_eof(&c->cipher,c->epoch,now);if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_WAIT)return event_fail(c,event_cipher_error(r));if(!c->deadline)c->deadline=now+1000;if(cp_ip6_tcp_close(c->config.slot)==CP_IP6_WAIT&&(int32_t)(now-c->deadline)<0)return CP_EVENT_WAIT;return event_fail(c,CP_EVENT_CLOSED);}
  if(state!=CP_TCP_CONNECTED)return event_fail(c,CP_EVENT_CLOSED);return CP_EVENT_WAIT;
 }return c->cipher.rx_ready?CP_EVENT_OK:CP_EVENT_WAIT;
}
uint32_t cp_event_ip6_plain(CP_EVENT_IP6*c,const uint8_t**p,uint32_t*n,uint32_t*t,uint32_t now){uint32_t r;if(p)*p=0;if(n)*n=0;if(t)*t=0;if(!event_current(c)){if(c&&c->active)cp_event_ip6_stop(c);return CP_EVENT_STALE;}if(!c->committed||!c->started)return CP_EVENT_WAIT;r=cp_cipher_plain(&c->cipher,c->epoch,p,n,t,now);if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_WAIT&&r!=CP_CIPHER_INVALID)return event_fail(c,event_cipher_error(r));return r;}
uint32_t cp_event_ip6_consume(CP_EVENT_IP6*c,uint32_t token,uint32_t now){uint32_t r;if(!event_current(c)){if(c&&c->active)cp_event_ip6_stop(c);return CP_EVENT_STALE;}if(!c->committed||!c->started)return CP_EVENT_WAIT;r=cp_cipher_consume(&c->cipher,c->epoch,token,now);if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_STALE)return event_fail(c,event_cipher_error(r));return r;}
uint32_t cp_event_ip6_send(CP_EVENT_IP6*c,const uint8_t*p,uint32_t n,uint32_t now){uint32_t r;if(!event_current(c)){if(c&&c->active)cp_event_ip6_stop(c);return CP_EVENT_STALE;}if(!c->committed||!c->started)return CP_EVENT_WAIT;r=cp_cipher_seal(&c->cipher,c->epoch,p,n,now);if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_WAIT&&r!=CP_CIPHER_INVALID)return event_fail(c,event_cipher_error(r));return r;}
