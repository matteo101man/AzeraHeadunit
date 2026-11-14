#ifndef AZERA_BRIDGE_PROTOCOL_H
#define AZERA_BRIDGE_PROTOCOL_H
#include <stdint.h>
#include <stddef.h>

#define AB_FRAME 20
#define AB_PAYLOAD 8
#define AB_MESSAGE 192
#define AB_QUEUE 32
#define AB_START 1
#define AB_END 2
#define AB_PING 1
#define AB_PONG 2
#define AB_TEXT 3
#define AB_RECEIPT 4
/* TinyUSB example VID: isolated lab use only, not an assigned product identity. */
#define AB_VID 0xcafe
#define AB_PID 0x40a3
#define AB_RELEASE 0x0100
#define AB_INFO 0x40
#define AB_PEEK 0x41
#define AB_ACK 0x42
#define AB_PUT 0x43

static void ab_copy(void *d, const void *s, unsigned n) {
    unsigned i; for (i=0;i<n;i++) ((uint8_t*)d)[i]=((const uint8_t*)s)[i];
}
static void ab_zero(void *p, unsigned n) { unsigned i; for(i=0;i<n;i++) ((uint8_t*)p)[i]=0; }
static uint16_t ab_u16(const uint8_t *p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
static uint32_t ab_u32(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
static void ab_w16(uint8_t *p,uint16_t x) {p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8);}
static void ab_w32(uint8_t *p,uint32_t x) {unsigned i;for(i=0;i<4;i++)p[i]=(uint8_t)(x>>(i*8));}
static uint32_t ab_crc(const uint8_t *p,unsigned n) {
    uint32_t c=0xffffffffu; unsigned i,k;
    for(i=0;i<n;i++){c^=p[i];for(k=0;k<8;k++)c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}
    return ~c;
}
static int ab_valid(const uint8_t *f) {
    unsigned i;
    if(f[0]!='A'||f[1]!='Z'||f[2]!=1||f[3]<1||f[3]>4||f[6]>8||(f[7]&~3))return 0;
    if(!f[6] && f[7]!=(AB_START|AB_END))return 0;
    for(i=f[6];i<8;i++)if(f[8+i])return 0;
    return ab_u32(f+16)==ab_crc(f,16);
}
static int ab_encode(uint8_t *f,unsigned type,uint16_t seq,unsigned flags,const uint8_t *p,unsigned n) {
    if(n>8||type<1||type>4||(flags&~3)||(!n&&flags!=3))return 0;
    ab_zero(f,20);f[0]='A';f[1]='Z';f[2]=1;f[3]=(uint8_t)type;
    ab_w16(f+4,seq);f[6]=(uint8_t)n;f[7]=(uint8_t)flags;
    if(n){ab_copy(f+8,p,n);}
    ab_w32(f+16,ab_crc(f,16));return 1;
}
typedef struct {
    uint8_t frames[AB_QUEUE][AB_FRAME],last[AB_FRAME];
    unsigned head,count,has_last;
} ABQueue;
/* Callers serialize access. A full queue does not advance sequence state. */
static int ab_push(ABQueue *q,const uint8_t *f) {
    unsigned i;uint16_t s;
    if(!ab_valid(f))return 0;
    s=ab_u16(f+4);
    if(q->has_last){
        if(s==ab_u16(q->last+4)){
            for(i=0;i<20;i++)if(f[i]!=q->last[i])return 0;
            return 2; /* idempotent retry of last accepted frame */
        }
        if(s!=(uint16_t)(ab_u16(q->last+4)+1))return 0;
    }
    if(q->count==AB_QUEUE)return 0;
    ab_copy(q->frames[(q->head+q->count)%AB_QUEUE],f,20);q->count++;
    ab_copy(q->last,f,20);q->has_last=1;return 1;
}
static int ab_peek(const ABQueue *q,uint8_t *out) {
    if(!q->count){ab_zero(out,20);return 0;}
    ab_copy(out,q->frames[q->head],20);return 1;
}
static int ab_ack(ABQueue *q,uint16_t seq) {
    if(!q->count||ab_u16(q->frames[q->head]+4)!=seq)return 0;
    q->head=(q->head+1)%AB_QUEUE;q->count--;return 1;
}
typedef struct {
    uint8_t bytes[AB_MESSAGE+1],kind;unsigned used,active;uint16_t next;
} ABAssembler;
/* 1=complete, 0=in progress, -1=invalid. No application side effects here. */
static int ab_assemble(ABAssembler *a,const uint8_t *f) {
    uint16_t seq;
    if(!ab_valid(f)){a->active=0;return -1;}seq=ab_u16(f+4);
    if(f[7]&AB_START){a->used=0;a->kind=f[3];a->next=seq;a->active=1;}
    if(!a->active||a->kind!=f[3]||a->next!=seq||a->used+f[6]>AB_MESSAGE){a->active=0;return -1;}
    ab_copy(a->bytes+a->used,f+8,f[6]);a->used+=f[6];a->next=(uint16_t)(seq+1);
    if(f[7]&AB_END){a->active=0;a->bytes[a->used]=0;return 1;}return 0;
}
#endif
