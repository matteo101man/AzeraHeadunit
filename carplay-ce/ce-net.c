/* SPDX-License-Identifier: GPL-3.0-or-later
 * Ethernet miniport for the original Azera CE NDIS 4.0 ABI, not desktop NDIS.
 * No USB calls here. The enclosing owner supplies negotiated MAC/link/frames.
 * No automatic registration or factory registry changes. */
#include "ce-net.h"
#define NS_OK 0u
#define NS_UNSUPPORTED 0xc00000bbu
#define NS_RESOURCES 0xc000009au
#define NS_LENGTH 0xc0010014u
#define NS_SHORT 0xc0010016u
#define NS_INVALID 0xc0010015u
#define NS_NOTREADY 0xc0010011u
#define NS_RX_RESOURCES 0xc000009au
typedef struct{uint8_t major,minor;uint16_t pad;uint32_t reserved;
 void*hang;void*disable;void*enable;void*halt;void*interrupt;void*initialize;void*isr;
 void*query;void*reconfigure;void*reset;void*send;void*set;void*transfer;
 void*return_packet;void*send_packets;void*allocate_complete;
} CP_NDIS4;
_Static_assert(sizeof(CP_NDIS4)==72,"Original CE NDIS4 characteristics");
typedef struct{void*next;void*data;uint32_t bytes;} CP_NDIS_BUFFER;
typedef struct{
 CPNH ndis,wrapper,miniport,mapping,mutex,event,thread,packet_pool,buffer_pool,packet,buffer;
 CP_NET_SHARED*shared;volatile uint32_t stop;uint32_t epoch,filter,lookahead,link,multicast_bytes;
 uint8_t mac[6],multicast[192],receive[1516];
 void(*init_wrapper)(CPNH*,void*,void*);
 uint32_t(*register_miniport)(CPNH,CP_NDIS4*,uint32_t);
 void(*terminate)(CPNH,void*);
 void(*attributes)(CPNH,void*,uint32_t,uint32_t,uint32_t);
 void(*allocate_packets)(uint32_t*,CPNH*,uint32_t,uint32_t);
 void(*allocate_packet)(uint32_t*,CPNH*,CPNH);
 void(*free_packet)(CPNH);void(*free_packets)(CPNH);
 void(*allocate_buffers)(uint32_t*,CPNH*,uint32_t);
 void(*allocate_buffer)(uint32_t*,CPNH*,CPNH,void*,uint32_t);
 void(*free_buffer)(CPNH);void(*free_buffers)(CPNH);
 void(*packet_status)(CPNH,uint32_t);
 void(*indicate_status)(CPNH,uint32_t,void*,uint32_t);
 void(*status_complete)(CPNH);
} CP_NET_ADAPTER;
static CP_NET_ADAPTER a;
static int cpn_lock(void){uint32_t result;if(!a.mutex)return 0;result=WaitForSingleObject(a.mutex,0);
 if(result==128){a.stop=1;ReleaseMutex(a.mutex);return 0;}return result==0;}
static uint32_t cpn_online(void){return a.shared&&a.shared->epoch==a.epoch&&a.shared->online&&GetTickCount()-a.shared->heartbeat<=3000;}
static uint32_t cpn_oids[]={0x10101,0x10102,0x10103,0x10104,0x10105,0x10106,0x10107,0x10108,0x10109,0x1010a,0x1010b,0x1010c,0x1010d,0x1010e,0x1010f,0x10110,0x10111,0x10112,0x10113,0x10114,0x10115,0x10116,0x20101,0x20102,0x20103,0x20104,0x20105,0x1010101,0x1010102,0x1010103,0x1010104};
static uint32_t cpn_query_locked(void*ctx,uint32_t oid,void*out,uint32_t n,uint32_t*written,uint32_t*needed){
 uint32_t v=0,bytes=4;uint16_t version=0x0400;const void*data=&v;
 static const char vendor[]="Azera NCM Ethernet";(void)ctx;*written=*needed=0;
 if(a.shared){a.shared->queries++;a.shared->last_oid=oid;}
 switch(oid){
 case 0x10101:data=cpn_oids;bytes=sizeof cpn_oids;break;
 case 0x10102:case 0x10103:case 0x10104:case 0x10112:v=0;break;
 case 0x10105:case 0x10106:v=1500;break;
 case 0x10107:v=120000;break; /* Conservative nominal 12 Mb/s, not measured. */
 case 0x10108:case 0x10109:v=CPN_SLOTS*CPN_FRAME;break;
 case 0x1010a:case 0x1010b:case 0x10111:v=CPN_FRAME;break;
 case 0x1010c:v=0xffffff;break;
 case 0x1010d:data=vendor;bytes=sizeof vendor;break;
 case 0x1010e:v=a.filter;break;case 0x1010f:v=a.lookahead;break;
 case 0x10110:data=&version;bytes=2;break;
 case 0x10113:v=1|2|4|8;break; /* Copy lookahead, serialized RX, no pending transfer, NDIS loopback. */
 case 0x10114:v=cpn_online()?0:1;break;
 case 0x10115:v=1;break;case 0x10116:v=0x10000;break;
 case 0x20101:v=a.shared?a.shared->tx_ok:0;break;case 0x20102:v=a.shared?a.shared->rx_ok:0;break;
 case 0x20103:case 0x20104:case 0x20105:v=0;break;
 case 0x1010101:case 0x1010102:data=a.mac;bytes=6;break;
 case 0x1010103:data=a.multicast;bytes=a.multicast_bytes;break;case 0x1010104:v=32;break;
 default:return NS_UNSUPPORTED;
 }
 *needed=bytes;if(n<bytes)return NS_SHORT;if(bytes)cpn_copy(out,data,bytes);*written=bytes;*needed=0;return NS_OK;
}
static uint32_t cpn_set_locked(void*ctx,uint32_t oid,const void*data,uint32_t n,uint32_t*read,uint32_t*needed){uint32_t v;(void)ctx;*read=*needed=0;
 if(a.shared){a.shared->sets++;a.shared->last_oid=oid;}
 if(oid==0x1010103){if(n%6||n>192){*needed=192;return NS_LENGTH;}cpn_copy(a.multicast,data,n);a.multicast_bytes=n;*read=n;return NS_OK;}
 if(oid!=0x1010e&&oid!=0x1010f&&oid!=0x10112)return NS_UNSUPPORTED;
 if(n!=4){*needed=4;return NS_LENGTH;}cpn_copy(&v,data,4);
 if(oid==0x1010e){if(v&~0x2fu)return NS_UNSUPPORTED;a.filter=v;}
 else if(oid==0x1010f){if(v>1500)return NS_INVALID;a.lookahead=v;}
 else if(v)return NS_UNSUPPORTED;
 *read=4;return NS_OK;
}
static uint32_t cpn_query(void*ctx,uint32_t oid,void*out,uint32_t n,uint32_t*written,uint32_t*needed){uint32_t status;*written=*needed=0;
 if(!cpn_lock())return NS_RESOURCES;status=cpn_query_locked(ctx,oid,out,n,written,needed);ReleaseMutex(a.mutex);return status;}
static uint32_t cpn_set(void*ctx,uint32_t oid,const void*data,uint32_t n,uint32_t*read,uint32_t*needed){uint32_t status;*read=*needed=0;
 if(!cpn_lock())return NS_RESOURCES;status=cpn_set_locked(ctx,oid,data,n,read,needed);ReleaseMutex(a.mutex);return status;}
static uint32_t cpn_send(void*ctx,void*packet,uint32_t flags){CP_NDIS_BUFFER*b;CP_NET_FRAME*f;uint32_t n=0,segments=0;(void)ctx;(void)flags;
 if(a.stop||!a.shared||!a.shared->online)return NS_NOTREADY;
 if(!cpn_lock())return NS_RESOURCES;
 if(a.shared->epoch!=a.epoch||GetTickCount()-a.shared->heartbeat>3000){ReleaseMutex(a.mutex);return NS_NOTREADY;}
 if(a.shared->tx.write-a.shared->tx.read>=CPN_SLOTS){a.shared->tx_full++;ReleaseMutex(a.mutex);return NS_RESOURCES;}
 f=&a.shared->tx.frames[a.shared->tx.write%CPN_SLOTS];b=*(CP_NDIS_BUFFER**)((uint8_t*)packet+8);
 while(b){if(++segments>64||b->bytes>CPN_FRAME-n){ReleaseMutex(a.mutex);return NS_LENGTH;}
  if(b->bytes)cpn_copy(f->data+n,b->data,b->bytes);n+=b->bytes;b=b->next;}
 if(n<14){ReleaseMutex(a.mutex);return NS_LENGTH;}f->bytes=n;a.shared->tx.write++;a.shared->tx_ok++;ReleaseMutex(a.mutex);return NS_OK;
}
static int cpn_accept(const uint8_t*frame){uint32_t i,j;int broadcast=1;
 if(a.filter&0x20)return 1;for(i=0;i<6;i++)if(frame[i]!=255)broadcast=0;
 if(broadcast)return (a.filter&8)!=0;
 if(frame[0]&1){if(a.filter&4)return 1;if(!(a.filter&2))return 0;
  for(i=0;i<a.multicast_bytes;i+=6){for(j=0;j<6&&frame[j]==a.multicast[i+j];j++);if(j==6)return 1;}return 0;}
 for(i=0;i<6&&frame[i]==a.mac[i];i++);return i==6&&(a.filter&1);
}
static uint32_t cpn_worker(void*unused){uint32_t n,up,wait=25,burst=0;int accept;void(*indicate)(CPNH,CPNH*,uint32_t);(void)unused;
 while(!a.stop){if(wait)WaitForSingleObject(a.event,wait);wait=25;if(a.stop)break;if(!cpn_lock())continue;
  up=cpn_online();n=up?cpn_get(&a.shared->rx,a.receive):0;accept=n&&cpn_accept(a.receive);ReleaseMutex(a.mutex);
  if(up!=a.link){a.link=up;a.indicate_status(a.miniport,up?0x4001000b:0x4001000c,0,0);a.status_complete(a.miniport);a.shared->last_status=up?0x4001000b:0x4001000c;}
  if(accept){
   /* CE's NDIS_BUFFER is {next,data,length}; packet private head/tail are +8/+12.
    * NDIS_STATUS_RESOURCES requires synchronous protocol copies; never retain
    * a USB buffer or wait for ReturnPacket with this reused receive allocation. */
   ((CP_NDIS_BUFFER*)a.buffer)->bytes=n;
   *(CPNH*)((uint8_t*)a.packet+8)=a.buffer;*(CPNH*)((uint8_t*)a.packet+12)=a.buffer;
   *((uint8_t*)a.packet+28)=0;a.packet_status(a.packet,NS_RX_RESOURCES);
   indicate=*(void(**)(CPNH,CPNH*,uint32_t))((uint8_t*)a.miniport+0x108);
   if(indicate){indicate(a.miniport,&a.packet,1);a.shared->rx_ok++;}else a.shared->rx_drop++;
  }
  /* Event signals coalesce. Drain the bounded queue instead of sleeping per
   * frame, while yielding between batches so stop/control work can run. */
  if(n){wait=0;if(++burst==CPN_SLOTS){Sleep(0);burst=0;}}else burst=0;
 }
 return 0;
}
static void cpn_release(void){
 if(a.buffer){a.free_buffer(a.buffer);a.buffer=0;}if(a.packet){a.free_packet(a.packet);a.packet=0;}
 if(a.buffer_pool){a.free_buffers(a.buffer_pool);a.buffer_pool=0;}if(a.packet_pool){a.free_packets(a.packet_pool);a.packet_pool=0;}
 if(a.shared){a.shared->halted=1;UnmapViewOfFile(a.shared);a.shared=0;}
 if(a.mapping){CloseHandle(a.mapping);a.mapping=0;}if(a.mutex){CloseHandle(a.mutex);a.mutex=0;}if(a.event){CloseHandle(a.event);a.event=0;}
 a.miniport=0;
}
static void cpn_halt(void*ctx){(void)ctx;a.stop=1;if(a.event)EventModify(a.event,3);
 if(a.thread){WaitForSingleObject(a.thread,0xffffffffu);CloseHandle(a.thread);a.thread=0;}cpn_release();}
static uint32_t cpn_reset(uint32_t*addressing,void*ctx){(void)ctx;*addressing=0;return NS_OK;}
static uint32_t cpn_transfer(void*p,uint32_t*bytes,void*ctx,void*receive,uint32_t offset,uint32_t n){(void)p;(void)ctx;(void)receive;(void)offset;(void)n;*bytes=0;return NS_UNSUPPORTED;}
static void cpn_return(void*ctx,void*p){(void)ctx;(void)p;}
static uint32_t cpn_initialize(uint32_t*error,uint32_t*selected,uint32_t*media,uint32_t count,CPNH handle,void*config){uint32_t i,status,nonzero=0;int exists;(void)config;*error=0;
 if(a.miniport)return NS_RESOURCES;for(i=0;i<count&&media[i]!=0;i++);if(i==count)return NS_UNSUPPORTED;*selected=i;
 a.mapping=CreateFileMappingW((CPNH)0xffffffffu,0,4,0,sizeof(CP_NET_SHARED),CPN_MAP);exists=GetLastError()==183;
 if(!a.mapping||!exists)goto fail;a.shared=MapViewOfFile(a.mapping,2,0,0,sizeof(CP_NET_SHARED));
 a.mutex=CreateMutexW(0,0,CPN_LOCK);a.event=CreateEventW(0,0,0,CPN_EVENT);
 if(!a.shared||!a.mutex||!a.event||!cpn_lock())goto fail;
 for(i=0;i<6;i++)nonzero|=a.shared->mac[i];
 exists=a.shared->magic==CPN_MAGIC&&a.shared->version==1&&a.shared->size==sizeof(CP_NET_SHARED)&&a.shared->epoch&&nonzero&&!(a.shared->mac[0]&1)&&a.shared->tx.write-a.shared->tx.read<=CPN_SLOTS&&a.shared->rx.write-a.shared->rx.read<=CPN_SLOTS;
 if(exists){a.epoch=a.shared->epoch;cpn_copy(a.mac,a.shared->mac,6);a.link=!!a.shared->online;}ReleaseMutex(a.mutex);if(!exists)goto fail;
 a.allocate_packets(&status,&a.packet_pool,1,0);if(status)goto fail;
 a.allocate_packet(&status,&a.packet,a.packet_pool);if(status)goto fail;
 a.allocate_buffers(&status,&a.buffer_pool,1);if(status)goto fail;
 a.allocate_buffer(&status,&a.buffer,a.buffer_pool,a.receive,CPN_FRAME);if(status)goto fail;
 a.miniport=handle;a.lookahead=1500;a.filter=0;a.multicast_bytes=0;a.stop=0;
 a.attributes(handle,&a,0,0x20,0); /* Deserialized software adapter, Internal bus. */
 a.thread=CreateThread(0,0,cpn_worker,0,0,0);if(!a.thread)goto fail;
 a.shared->initialized=1;return NS_OK;
fail:cpn_release();return NS_RESOURCES;
}
uint32_t DriverEntry(void*driver,void*path){CP_NDIS4 c;uint32_t status;
 if(a.ndis)return NS_RESOURCES;a.ndis=LoadLibraryW(NW("ndis.dll"));if(!a.ndis)return NS_RESOURCES;
#define NPROC(field,name) a.field=(void*)GetProcAddressW(a.ndis,NW(name));if(!a.field)goto fail
 NPROC(init_wrapper,"NdisInitializeWrapper");NPROC(register_miniport,"NdisMRegisterMiniport");NPROC(terminate,"NdisTerminateWrapper");NPROC(attributes,"NdisMSetAttributesEx");
 NPROC(allocate_packets,"NdisAllocatePacketPool");NPROC(allocate_packet,"NdisAllocatePacket");NPROC(free_packet,"NdisFreePacket");NPROC(free_packets,"NdisFreePacketPool");
 NPROC(allocate_buffers,"NdisAllocateBufferPool");NPROC(allocate_buffer,"NdisAllocateBuffer");NPROC(free_buffer,"NdisFreeBuffer");NPROC(free_buffers,"NdisFreeBufferPool");
 NPROC(packet_status,"NdisSetPacketStatus");NPROC(indicate_status,"NdisMIndicateStatus");NPROC(status_complete,"NdisMIndicateStatusComplete");
#undef NPROC
 a.init_wrapper(&a.wrapper,driver,path);if(!a.wrapper)goto fail;
 cpn_zero(&c,sizeof c);c.major=4;c.initialize=cpn_initialize;c.halt=cpn_halt;c.query=cpn_query;c.set=cpn_set;c.send=cpn_send;c.reset=cpn_reset;c.transfer=cpn_transfer;c.return_packet=cpn_return;
 status=a.register_miniport(a.wrapper,&c,sizeof c);if(!status)return status;
 a.terminate(a.wrapper,0);a.wrapper=0;
fail:FreeLibrary(a.ndis);a.ndis=0;return NS_RESOURCES;
}
int DllEntry(CPNH module,uint32_t reason,void*reserved){(void)module;(void)reserved;
 if(!reason&&a.ndis){FreeLibrary(a.ndis);a.ndis=0;}return 1;}
