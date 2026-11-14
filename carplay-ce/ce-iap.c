/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Single-owner iAP2 to original CE USB API adapter. See LICENSE/NOTICE. */
#include "ce-iap.h"
static uint32_t cia_fail(CP_CE_IAP*c,uint32_t error){if(c->link)cp_iap_eof(c->link,c->epoch);c->active=0;c->error=error;return error;}
void cp_ce_iap_stop(CP_CE_IAP*c){if(!c)return;if(c->link)cp_iap_eof(c->link,c->epoch);c->active=0;c->rx_size=c->rx_offset=0;c->io=0;c->link=0;}
uint32_t cp_ce_iap_start(CP_CE_IAP*c,CP_CE_IO*io,CP_IAP_LINK*link,uint32_t epoch,int initiate,uint32_t now){uint32_t r;
 if(!c||!io||!link||!epoch||c->active||c->io||c->link||c->error||io->epoch!=epoch||link->epoch!=epoch||io->opened!=1||io->pending||link->state!=CP_IAP_IDLE)return CP_IAPIO_INVALID;
 r=cp_iap_start(link,epoch,initiate,now);if(r)return CP_IAPIO_INVALID;c->io=io;c->link=link;c->epoch=epoch;c->active=1;return CP_IAPIO_OK;
}
static uint32_t cia_feed(CP_CE_IAP*c,uint32_t now){uint32_t used=0,r;
 r=cp_iap_feed(c->link,c->epoch,c->rx+c->rx_offset,c->rx_size-c->rx_offset,now,&used);c->rx_offset+=used;
 if(c->rx_offset==c->rx_size)c->rx_offset=c->rx_size=0;
 if(r==CP_IAP_WAIT)return CP_IAPIO_WAIT;if(r!=CP_IAP_OK)return cia_fail(c,CP_IAPIO_LINK);return CP_IAPIO_OK;
}
uint32_t cp_ce_iap_step(CP_CE_IAP*c,uint32_t now,uint32_t read_timeout,uint32_t write_timeout){uint32_t r,i,n,used;
 if(!c)return CP_IAPIO_INVALID;if(c->error)return c->error;if(!c->active||!c->io||!c->link)return CP_IAPIO_INVALID;
 if(c->io->epoch!=c->epoch||c->link->epoch!=c->epoch)return cia_fail(c,CP_IAPIO_STALE);
 if(c->io->opened!=1)return cia_fail(c,CP_IAPIO_INVALID);
 r=cp_iap_tick(c->link,c->epoch,now);if(r!=CP_IAP_OK&&r!=CP_IAP_WAIT)return cia_fail(c,CP_IAPIO_LINK);
 for(i=0;i<4;i++){
  r=cp_iap_output(c->link,c->tx,sizeof c->tx,&n);if(r==CP_IAP_WAIT)break;if(r)return cia_fail(c,CP_IAPIO_LINK);
  c->last_io=cp_ceio_write(c->io,c->tx,n,write_timeout);if(c->last_io)return cia_fail(c,CP_IAPIO_IO);
  c->tx_frames++;c->tx_bytes+=n;
 }
 /* A prior complete frame may be held by link backpressure after its source
  * span was consumed. Let it commit before accepting another USB read. */
 r=cp_iap_feed(c->link,c->epoch,0,0,now,&used);if(r==CP_IAP_WAIT)return CP_IAPIO_WAIT;if(r)return cia_fail(c,CP_IAPIO_LINK);
 if(c->rx_size){r=cia_feed(c,now);if(r)return r;if(c->rx_size)return CP_IAPIO_WAIT;}
 n=0;c->last_io=cp_ceio_read(c->io,c->rx,sizeof c->rx,read_timeout,&n);
 if(c->last_io==CPIO_TIMEOUT){c->idle_timeouts++;return CP_IAPIO_WAIT;}if(c->last_io)return cia_fail(c,CP_IAPIO_IO);
 if(n>sizeof c->rx)return cia_fail(c,CP_IAPIO_IO);c->rx_transfers++;c->rx_bytes+=n;if(!n)return CP_IAPIO_WAIT;
 c->rx_size=n;c->rx_offset=0;return cia_feed(c,now);
}
