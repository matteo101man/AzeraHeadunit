/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * CE NDIS/NCM integration; see LICENSE/NOTICE. No registry or USB claiming. */
#include "ce-net-ncm.h"
static int cnn_lock(CP_CE_NET_NCM*b){uint32_t r=WaitForSingleObject(b->mutex,10);
 if(r==128){ReleaseMutex(b->mutex);b->error=CP_NET_STALE;return 0;}return r==0;}
static int cnn_valid(CP_CE_NET_NCM*b){return b->shared&&b->shared->magic==CPN_MAGIC&&b->shared->size==sizeof(CP_NET_SHARED)&&b->shared->version==1&&b->shared->epoch==b->epoch;}
void cp_ce_net_ncm_close(CP_CE_NET_NCM*b){if(!b)return;
 if(b->shared){if(b->opened&&b->mutex&&cnn_lock(b)){if(cnn_valid(b))b->shared->online=0;ReleaseMutex(b->mutex);}UnmapViewOfFile(b->shared);b->shared=0;}
 if(b->mapping){CloseHandle(b->mapping);b->mapping=0;}if(b->mutex){CloseHandle(b->mutex);b->mutex=0;}if(b->event){CloseHandle(b->event);b->event=0;}b->opened=0;
}
uint32_t cp_ce_net_ncm_open(CP_CE_NET_NCM*b,CP_CE_IO*io,const CP_NCM_PARAMS*p,const uint8_t*mac,uint32_t epoch,int online){uint32_t i,nonzero=0;int exists;
 if(!b||!io||!p||!mac||!epoch||b->opened||b->mapping||io->epoch!=epoch||io->opened!=1||p->rx_max>32768||p->tx_max>32768||p->frame_max!=CPN_FRAME)return CP_NET_INVALID;
 for(i=0;i<6;i++)nonzero|=mac[i];if(!nonzero||(mac[0]&1))return CP_NET_INVALID;
 if(cp_ncm_build(p,b->frame,14,0,b->tx,sizeof b->tx,&i))return CP_NET_INVALID;
 b->io=io;b->parameters=*p;b->epoch=epoch;b->error=b->last_io=b->sequence=b->rx_index=b->view.count=0;
 b->tx_frames=b->rx_frames=b->timeouts=0;
 b->mapping=CreateFileMappingW((CPNH)0xffffffffu,0,4,0,sizeof(CP_NET_SHARED),CPN_MAP);exists=GetLastError()==183;
 if(!b->mapping||!exists)goto fail;b->shared=MapViewOfFile(b->mapping,2,0,0,sizeof(CP_NET_SHARED));
 b->mutex=CreateMutexW(0,0,CPN_LOCK);b->event=CreateEventW(0,0,0,CPN_EVENT);if(!b->shared||!b->mutex||!b->event||!cnn_lock(b))goto fail;
 exists=cnn_valid(b)&&!b->shared->initialized&&b->shared->tx.read==b->shared->tx.write&&b->shared->rx.read==b->shared->rx.write;
 if(exists){cpn_copy(b->shared->mac,mac,6);b->shared->online=!!online;b->shared->heartbeat=GetTickCount();}ReleaseMutex(b->mutex);if(!exists)goto fail;
 b->opened=1;return CP_NET_OK;
fail:cp_ce_net_ncm_close(b);return CP_NET_INVALID;
}
uint32_t cp_ce_net_ncm_link(CP_CE_NET_NCM*b,int online){if(!b||!b->opened)return CP_NET_INVALID;
 if(!cnn_lock(b))return b->error?b->error:CP_NET_WAIT;
 if(!cnn_valid(b)){ReleaseMutex(b->mutex);b->error=CP_NET_STALE;return b->error;}
 if(b->shared->online&&(!online||b->error)){
  b->shared->tx.read=b->shared->tx.write;b->shared->rx.read=b->shared->rx.write;b->view.count=b->rx_index=0;
 }
 b->shared->online=!!online&&!b->error;b->shared->heartbeat=GetTickCount();ReleaseMutex(b->mutex);return CP_NET_OK;
}
uint32_t cp_ce_net_ncm_step(CP_CE_NET_NCM*b,uint32_t read_timeout,uint32_t write_timeout){uint32_t n=0,written=0,r,i,at;int online;
 if(!b||!b->opened||!b->io)return CP_NET_INVALID;if(b->error)return b->error;
 if(!cnn_lock(b))return b->error?b->error:CP_NET_WAIT;
 if(!cnn_valid(b)){ReleaseMutex(b->mutex);b->error=CP_NET_STALE;return b->error;}
 b->shared->heartbeat=GetTickCount();online=!!b->shared->online;
 if(online)n=cpn_get(&b->shared->tx,b->frame);ReleaseMutex(b->mutex);if(!online)return CP_NET_WAIT;
 if(n){r=cp_ncm_build(&b->parameters,b->frame,n,b->sequence,b->tx,sizeof b->tx,&written);if(r)goto invalid;
  b->last_io=cp_ceio_write(b->io,b->tx,written,write_timeout);if(b->last_io)goto io_error;
  b->sequence=(b->sequence+1)&65535;b->tx_frames++;}
 /* Keep a full received NTB until every borrowed datagram has been copied.
  * A full NDIS queue must not overwrite frames or discard the remainder. */
 if(b->rx_index==b->view.count){b->rx_index=b->view.count=0;
  b->last_io=cp_ceio_read(b->io,b->rx,b->parameters.rx_max,read_timeout,&n);
  if(b->last_io==CPIO_TIMEOUT){b->timeouts++;return CP_NET_WAIT;}if(b->last_io)goto io_error;
  if(!n)return CP_NET_WAIT;r=cp_ncm_parse(&b->parameters,b->rx,n,&b->view);if(r)goto invalid;
 }
 if(!cnn_lock(b))return b->error?b->error:CP_NET_WAIT;
 if(!cnn_valid(b)){ReleaseMutex(b->mutex);b->error=CP_NET_STALE;return b->error;}
 b->shared->heartbeat=GetTickCount();i=b->rx_index;
 for(;b->rx_index<b->view.count;b->rx_index++){
  at=b->view.offset[b->rx_index];n=b->view.length[b->rx_index];
  if(!cpn_put(&b->shared->rx,b->rx+at,n))break;b->rx_frames++;
 }
 ReleaseMutex(b->mutex);if(b->rx_index!=i)EventModify(b->event,3);
 return b->rx_index<b->view.count?CP_NET_WAIT:CP_NET_OK;
invalid:b->error=CP_NET_INVALID;cp_ce_net_ncm_link(b,0);return b->error;
io_error:b->error=CP_NET_IO;cp_ce_net_ncm_link(b,0);return b->error;
}
