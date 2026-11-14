#include <assert.h>
#include <stdio.h>
#include "../shared/bridge_protocol.h"
int main(void) {
    ABQueue q={0};ABAssembler a={0};uint8_t f[20],g[20];unsigned i,j;
    assert(ab_crc((const uint8_t*)"123456789",9)==0xcbf43926);
    assert(ab_encode(f,AB_TEXT,65535,3,(const uint8_t*)"hello",5));
    assert(ab_valid(f));
    for(i=0;i<20;i++)for(j=0;j<8;j++) {
        ab_copy(g,f,20);g[i]^=1u<<j;assert(!ab_valid(g));
    }
    assert(ab_push(&q,f)==1);assert(ab_push(&q,f)==2);assert(q.count==1);
    assert(ab_peek(&q,g));assert(q.count==1);assert(!ab_ack(&q,0));assert(ab_ack(&q,65535));
    assert(ab_push(&q,f)==2);assert(!q.count);
    assert(ab_encode(f,AB_TEXT,0,3,(const uint8_t*)"wrap",4));assert(ab_push(&q,f)==1);
    assert(ab_encode(g,AB_TEXT,0,3,(const uint8_t*)"evil",4));assert(!ab_push(&q,g));
    for(i=1;i<32;i++){ab_encode(f,AB_TEXT,i,3,0,0);assert(ab_push(&q,f)==1);}
    ab_encode(f,AB_TEXT,32,3,0,0);assert(!ab_push(&q,f));assert(ab_ack(&q,0));assert(ab_push(&q,f)==1);
    ab_encode(f,AB_TEXT,34,3,0,0);assert(!ab_push(&q,f));
    ab_encode(f,AB_TEXT,10,1,(const uint8_t*)"abcdefgh",8);assert(ab_assemble(&a,f)==0);
    ab_encode(f,AB_TEXT,12,2,(const uint8_t*)"lost",4);assert(ab_assemble(&a,f)==-1);
    ab_encode(f,AB_TEXT,13,2,(const uint8_t*)"orphan",6);assert(ab_assemble(&a,f)==-1);
    for(i=0;i<24;i++) {
        ab_encode(f,AB_TEXT,i,i==0?1:i==23?2:0,(const uint8_t*)"12345678",8);
        assert(ab_assemble(&a,f)==(i==23?1:0));
    }
    assert(a.used==192&&a.bytes[192]==0);
    for(i=0;i<25;i++) {
        ab_encode(f,AB_TEXT,i,i==0?1:i==24?2:0,(const uint8_t*)"12345678",8);
        assert(ab_assemble(&a,f)==(i==24?-1:0));
    }
    assert(!ab_encode(f,0,0,3,0,0));assert(!ab_encode(f,3,0,0,0,0));
    puts("PASS: CRC vector, 160 corruptions, duplicates, sequence wrap/gaps, ACK, backpressure, reassembly and size limits");
    return 0;
}
