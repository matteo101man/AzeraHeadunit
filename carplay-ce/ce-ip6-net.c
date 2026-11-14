/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-ip6-net.h"
static uint32_t cin_lock(CP_CE_IP6_NET*c){uint32_t r=WaitForSingleObject(c->mutex,10);
 if(r==128){ReleaseMutex(c->mutex);c->error=CP_IP6_ERROR;return CP_IP6_ERROR;}return r==0?CP_IP6_OK:CP_IP6_WAIT;}
static int cin_valid(CP_CE_IP6_NET*c){return c->shared&&c->shared->magic==CPN_MAGIC&&c->shared->size==sizeof(CP_NET_SHARED)&&c->shared->version==1&&c->shared->epoch==c->epoch;}
static void cin_retire(CP_CE_IP6_NET*c){if(c->active)cp_ip6_stop();c->active=0;c->rx_pending=c->tx_pending=0;}
void cp_ce_ip6_net_stop(CP_CE_IP6_NET*c){if(!c)return;cin_retire(c);c->shared=0;c->mutex=0;c->random=0;c->epoch=0;}
uint32_t cp_ce_ip6_net_bind(CP_CE_IP6_NET*c,CP_NET_SHARED*s,CPNH mutex,uint32_t epoch,uint32_t(*random)(void)){uint32_t r,i,nonzero=0;
 if(!c||!s||!mutex||!epoch||!random||c->active||c->shared)return CP_IP6_INVALID;
 c->shared=s;c->mutex=mutex;c->epoch=epoch;c->random=random;r=cin_lock(c);if(r){c->shared=0;c->mutex=0;return r;}
 if(!cin_valid(c)){ReleaseMutex(mutex);c->error=CP_IP6_INVALID;return c->error;}
 for(i=0;i<6;i++)nonzero|=s->mac[i];if(!nonzero||(s->mac[0]&1)){ReleaseMutex(mutex);c->error=CP_IP6_INVALID;return c->error;}
 cpn_copy(c->mac,s->mac,6);ReleaseMutex(mutex);return CP_IP6_OK;
}
uint32_t cp_ce_ip6_net_step(CP_CE_IP6_NET*c,uint32_t now){uint32_t r,i,n;int online;
 if(!c||!c->shared||!c->mutex)return CP_IP6_INVALID;if(c->error)return c->error;
 r=cin_lock(c);if(r)return r;
 if(!cin_valid(c)){ReleaseMutex(c->mutex);c->error=CP_IP6_INVALID;cin_retire(c);return c->error;}
 for(i=0;i<6;i++)if(c->mac[i]!=c->shared->mac[i]){ReleaseMutex(c->mutex);c->error=CP_IP6_INVALID;cin_retire(c);return c->error;}
 online=c->shared->online&&now-c->shared->heartbeat<=3000;
 if(!online&&c->active){c->shared->tx.read=c->shared->tx.write;c->shared->rx.read=c->shared->rx.write;}
 ReleaseMutex(c->mutex);
 if(!online){cin_retire(c);return CP_IP6_WAIT;}
 if(!c->active){r=cp_ip6_start(c->mac,now,c->random);if(r){c->error=r;return r;}c->active=1;c->generation++;}
 cp_ip6_tick(now);
 for(i=0;i<CPN_SLOTS;i++){
  if(!c->rx_pending){r=cin_lock(c);if(r)return r;if(!cin_valid(c)||!c->shared->online){ReleaseMutex(c->mutex);return CP_IP6_WAIT;}
   c->rx_pending=cpn_get(&c->shared->rx,c->rx);ReleaseMutex(c->mutex);if(!c->rx_pending)break;}
  if(c->rx[12]==0x86&&c->rx[13]==0xdd){r=cp_ip6_input(c->rx,c->rx_pending);if(r==CP_IP6_WAIT)return r;if(r){c->error=r;return r;}c->rx_frames++;}
  c->rx_pending=0;
 }
 for(i=0;i<CPN_SLOTS;i++){
  r=cin_lock(c);if(r)return r;if(!cin_valid(c)||!c->shared->online){ReleaseMutex(c->mutex);return CP_IP6_WAIT;}
  if(c->shared->tx.write-c->shared->tx.read>=CPN_SLOTS){ReleaseMutex(c->mutex);return CP_IP6_WAIT;}
  if(!c->tx_pending){r=cp_ip6_output(c->tx,sizeof c->tx,&n);if(r==CP_IP6_WAIT){ReleaseMutex(c->mutex);break;}if(r){ReleaseMutex(c->mutex);c->error=r;return r;}c->tx_pending=n;}
  if(!cpn_put(&c->shared->tx,c->tx,c->tx_pending)){ReleaseMutex(c->mutex);return CP_IP6_WAIT;}c->tx_pending=0;c->tx_frames++;ReleaseMutex(c->mutex);
 }
 return CP_IP6_OK;
}
