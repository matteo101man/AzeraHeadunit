#include "timing-ip6.h"
CP_TIMING_IP6 owner;uint32_t lease=7,epoch=71,now=1000,peer_port=45402,open_error,send_error,read_error,opened,opens,closes,reads,sends,queued,input_bytes,from_port=45402,bad_peer,meta[32];uint8_t input[1452],sent[32];
uint32_t cp_ip6_udp_open(uint32_t slot,uint16_t port){(void)slot;(void)port;opens++;if(open_error)return open_error;if(opened)return 2;opened=1;return 0;}
uint32_t cp_ip6_udp_close(uint32_t slot){uint32_t i;(void)slot;closes++;opened=queued=input_bytes=0;for(i=0;i<sizeof input;i++)input[i]=0;return 0;}
uint32_t cp_ip6_udp_send(uint32_t slot,const uint8_t*peer,uint16_t port,const uint8_t*p,uint32_t n){uint32_t i;(void)slot;sends++;if(!opened||!peer||!port||n!=32)return 4;if(send_error)return send_error;for(i=0;i<32;i++)sent[i]=p[i];return 0;}
uint32_t cp_ip6_udp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n,uint8_t*peer,uint16_t*port){uint32_t i;(void)slot;reads++;*n=0;if(read_error)return read_error;if(!queued)return 1;if(input_bytes>cap)return 3;*n=input_bytes;for(i=0;i<input_bytes;i++)p[i]=input[i];for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=bad_peer?2:1;*port=(uint16_t)from_port;queued=0;return 0;}
static uint32_t erased(void){uint32_t i;for(i=0;i<sizeof owner.clock;i++)if(((uint8_t*)&owner.clock)[i])return 0;for(i=0;i<sizeof owner.config;i++)if(((uint8_t*)&owner.config)[i])return 0;for(i=0;i<sizeof owner.rx;i++)if(owner.rx[i])return 0;for(i=0;i<sizeof owner.tx;i++)if(owner.tx[i])return 0;return !owner.active&&!owner.owned&&!owner.queued;}
uint32_t Run(uint32_t op){uint32_t i;CP_TIMING_IP6_CONFIG cfg={2,45401,peer_port,&lease,{0xfe,0x80,0,0,0,0,0,0,0,0,0,0,0,0,0,1}};
 if(op==0)return cp_timing_ip6_begin(&owner,epoch,&cfg,now,UINT64_C(3890000000)<<32);
 if(op==1)return cp_timing_ip6_step(&owner,now);
 if(op==2)return cp_timing_ip6_commit(&owner,epoch,now);
 if(op==3){cp_timing_ip6_stop(&owner);return 0;}
 if(op==4){meta[0]=owner.active;meta[1]=owner.owned;meta[2]=owner.committed;meta[3]=owner.epoch;meta[4]=owner.generation;meta[5]=owner.clock.active;meta[6]=owner.clock.synced;meta[7]=owner.clock.samples;meta[8]=owner.received;meta[9]=owner.sent;meta[10]=owner.dropped;meta[11]=owner.expired;meta[12]=owner.requests;meta[13]=owner.replies;meta[14]=opens;meta[15]=closes;meta[16]=reads;meta[17]=sends;meta[18]=owner.queued;meta[20]=sizeof owner;meta[21]=erased();meta[22]=owner.clock.waiting;meta[23]=(uint32_t)owner.clock.ntp;meta[24]=(uint32_t)(owner.clock.ntp>>32);meta[25]=owner.next_request;meta[26]=opened;meta[27]=(uint32_t)owner.clock.pending;meta[28]=(uint32_t)(owner.clock.pending>>32);meta[29]=owner.error;return 0;}
 if(op==5)return erased();
 if(op==6){cp_timing_ip6_stop(&owner);for(i=0;i<sizeof owner;i++)((uint8_t*)&owner)[i]=0;lease=7;epoch=71;now=1000;peer_port=from_port=45402;open_error=send_error=read_error=opened=opens=closes=reads=sends=queued=input_bytes=bad_peer=0;return 0;}
 return 2;
}
