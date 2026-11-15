#include "audio-ip6.h"
CP_AUDIO_IP6 owner;CP_AUDIO_IP6_CONFIG cfg;uint32_t lease=7,input_lease=9,epoch=71,now=1000;
uint32_t opened[4],opens,closes,reads,sends,open_error_slot=99,open_error,close_error_slot=99,close_error,read_error,send_error;
uint32_t queued[4],input_bytes[4],source_port[4],bad_peer[4],sent_bytes,sent_slot,sent_port,token,view_bytes;
uint8_t input[4][1452],plain[1416],keys[64],payload[1416],sent[1452];const uint8_t*view;uint32_t payload_bytes=640,samples=320,meta[32];
#ifndef CP_AUDIO_REAL_IP6
uint32_t cp_ip6_udp_open(uint32_t slot,uint16_t port){opens++;if(slot==open_error_slot)return open_error;if(slot>=4||!port||opened[slot])return 2;opened[slot]=port;return 0;}
uint32_t cp_ip6_udp_close(uint32_t slot){closes++;if(slot==close_error_slot)return close_error;if(slot>=4)return 2;opened[slot]=queued[slot]=input_bytes[slot]=0;cp_crypto_wipe(input[slot],1452);return 0;}
uint32_t cp_ip6_udp_send(uint32_t slot,const uint8_t*peer,uint16_t port,const uint8_t*p,uint32_t n){sends++;if(send_error)return send_error;if(slot>=4||!opened[slot]||!peer||!port||n>1452)return 2;sent_slot=slot;sent_port=port;sent_bytes=n;{uint32_t i;for(i=0;i<n;i++)sent[i]=p[i];}return 0;}
uint32_t cp_ip6_udp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n,uint8_t*peer,uint16_t*port){uint32_t i;reads++;*n=0;if(read_error)return read_error;if(slot>=4||!opened[slot])return 2;if(!queued[slot])return 1;if(input_bytes[slot]>cap)return 3;*n=input_bytes[slot];for(i=0;i<*n;i++)p[i]=input[slot][i];for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=bad_peer[slot]?2:1;*port=(uint16_t)source_port[slot];queued[slot]=0;return 0;}
#endif
uint32_t random_number(void){return 12345;}
static uint32_t erased(void){uint32_t i;for(i=0;i<32;i++)if(owner.stream.read_key[i]||owner.stream.write_key[i])return 0;for(i=0;i<sizeof plain;i++)if(plain[i])return 0;for(i=0;i<sizeof owner.rx;i++)if(owner.rx[i]||owner.tx[i])return 0;return !owner.stream.active&&!owner.queued;}
uint32_t Run(uint32_t op){uint32_t i;
 switch(op){
 case 0:return cp_audio_ip6_begin(&owner,epoch,&cfg,keys,plain,sizeof plain,now);
 case 1:return cp_audio_ip6_step(&owner,now);
 case 2:return cp_audio_ip6_commit(&owner,epoch,now);
 case 3:return cp_audio_ip6_record(&owner,epoch,now);
 case 4:return cp_audio_ip6_output(&owner,epoch,&view,&view_bytes,&token,now);
 case 5:return cp_audio_ip6_consume(&owner,epoch,token,now);
 case 6:return cp_audio_ip6_send(&owner,epoch,payload,payload_bytes,samples,now);
 case 7:return cp_audio_ip6_stop(&owner);
 case 8:meta[0]=owner.active;meta[1]=owner.owned;meta[2]=owner.closing;meta[3]=owner.committed;meta[4]=owner.recorded;meta[5]=owner.received;meta[6]=owner.dropped;meta[7]=owner.controls;meta[8]=owner.sent;meta[9]=owner.expired;meta[10]=owner.queued;meta[11]=owner.queued_bytes;meta[12]=(uint32_t)owner.stream.nonce;meta[13]=(uint32_t)(owner.stream.nonce>>32);meta[14]=opens;meta[15]=closes;meta[16]=reads;meta[17]=sends;meta[18]=owner.stream.ready;meta[19]=owner.error;meta[20]=erased();meta[21]=sizeof owner;meta[22]=sizeof cfg;meta[23]=owner.stream.next_token;meta[24]=owner.stream.seen;meta[25]=(uint32_t)owner.stream.high;meta[26]=owner.stream.bytes;return 0;
 case 9:cp_audio_ip6_stop(&owner);cp_crypto_wipe(&owner,sizeof owner);cp_crypto_wipe(&cfg,sizeof cfg);for(i=0;i<4;i++)opened[i]=queued[i]=input_bytes[i]=bad_peer[i]=0,source_port[i]=7001;opens=closes=reads=sends=read_error=send_error=open_error=close_error=sent_bytes=0;open_error_slot=close_error_slot=99;lease=7;input_lease=9;epoch=71;now=1000;
  cfg=(CP_AUDIO_IP6_CONFIG){2,3,45403,45404,7001,0,100,16000,1,320,&lease,&input_lease,{0xfe,0x80,0,0,0,0,0,0,0,0,0,0,0,0,0,1}};for(i=0;i<64;i++)keys[i]=(uint8_t)i;payload_bytes=640;samples=320;return 0;
 case 10:lease++;return 0;
 case 11:input_lease++;return 0;
 case 12:cfg.frames=0;return 0;
 case 13:cfg.phone_port=0;return 0;
 case 14:cfg.peer_data_port=7001;return 0;
 case 15:cfg.control_slot=cfg.data_slot;return 0;
 case 16:return cp_audio_ip6_output(&owner,epoch,(const uint8_t**)&owner.stream.read_key[0],&view_bytes,&token,now);
 case 17:cfg.frames=709;return 0;
 case 18:cfg.lease=(const uint32_t*)plain;return 0;
 case 19:cfg.input_lease=cfg.lease;return 0;
 }return 99;
}
