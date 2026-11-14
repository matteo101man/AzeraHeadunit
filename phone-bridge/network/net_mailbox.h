#ifndef AZERA_NET_MAILBOX_H
#define AZERA_NET_MAILBOX_H
#include <stdint.h>
#define AN_MAGIC 0x314e5a41u
#define AN_CAPACITY 8192
#define AN_TRACE 64
typedef struct {uint32_t head,count;uint8_t bytes[AN_CAPACITY];} ANRing;
typedef struct {
 uint32_t magic,size,generation,heartbeat,online,session,error,trace_count;
 uint32_t trace[AN_TRACE][3];
 ANRing to_net,from_net;
} ANMailbox;
/* All fields/ring operations are serialized by AzeraBridgeLab.NetLock.v1. */
static void an_zero(void*p,unsigned n){unsigned i;for(i=0;i<n;i++)((uint8_t*)p)[i]=0;}
static void an_copy(void*d,const void*s,unsigned n){unsigned i;for(i=0;i<n;i++)((uint8_t*)d)[i]=((const uint8_t*)s)[i];}
static int an_ring_valid(const ANRing*r){return r->head<AN_CAPACITY&&r->count<=AN_CAPACITY;}
static unsigned an_put(ANRing*r,const uint8_t*p,unsigned n){unsigned i;if(!an_ring_valid(r))return 0;
 if(n>AN_CAPACITY-r->count)n=AN_CAPACITY-r->count;
 for(i=0;i<n;i++)r->bytes[(r->head+r->count+i)%AN_CAPACITY]=p[i];r->count+=n;return n;}
static unsigned an_get(ANRing*r,uint8_t*p,unsigned n){unsigned i;if(!an_ring_valid(r))return 0;
 if(n>r->count)n=r->count;for(i=0;i<n;i++)p[i]=r->bytes[(r->head+i)%AN_CAPACITY];
 r->head=(r->head+n)%AN_CAPACITY;r->count-=n;return n;}
#endif
