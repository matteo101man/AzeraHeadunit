#define Run ScreenBaseRun
#include "screen-stream-arm.c"
#undef Run
#include "screen-stream-ip6.h"
CP_SCREEN_IP6 owner;uint8_t tcp_input[524288];uint32_t tcp_bytes,tcp_offset,tcp_state=2,lease=1,slot=2,read_limit=4096,read_result,close_result,read_calls,close_calls,abort_calls,bad_read,netmeta[24];
uint32_t cp_ip6_tcp_state(uint32_t s,int32_t*error){(void)s;*error=0;return tcp_state;}
uint32_t cp_ip6_tcp_read(uint32_t s,uint8_t*out,uint32_t cap,uint32_t*n){uint32_t i,count=tcp_bytes-tcp_offset;(void)s;read_calls++;if(read_result){*n=0;return read_result;}if(count>cap)count=cap;if(count>read_limit)count=read_limit;for(i=0;i<count;i++)out[i]=tcp_input[tcp_offset+i];tcp_offset+=count;*n=bad_read?cap+1:count;return count?0:1;}
uint32_t cp_ip6_tcp_close(uint32_t s){(void)s;close_calls++;if(!close_result)tcp_state=0;return close_result;}
void cp_ip6_tcp_abort(uint32_t s){(void)s;abort_calls++;tcp_state=0;}
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 40:return cp_screen_ip6_begin(&owner,epoch,slot,&lease,key,body,plain,capacity);
 case 41:return cp_screen_ip6_step(&owner,now);
 case 42:return cp_screen_ip6_output(&owner,&view,&view_bytes,&view_token,now);
 case 43:return cp_screen_ip6_consume(&owner,token,now);
 case 44:cp_screen_ip6_stop(&owner);return 0;
 case 45:return sizeof owner;
 case 46:for(i=0;i<sizeof owner.rx;i++)if(owner.rx[i])return 0;for(i=0;i<capacity;i++)if(body[i]||plain[i])return 0;for(i=0;i<32;i++)if(owner.protocol.key[i])return 0;return !owner.active&&!owner.owned&&!owner.lease;
 case 47:netmeta[0]=owner.active;netmeta[1]=owner.owned;netmeta[2]=owner.error;netmeta[3]=owner.protocol.ready;netmeta[4]=owner.protocol.kind;netmeta[5]=owner.protocol.codec;netmeta[6]=owner.protocol.authenticated;netmeta[7]=owner.records;netmeta[8]=owner.frames;netmeta[9]=owner.configs;netmeta[10]=(uint32_t)owner.received;netmeta[11]=read_calls;netmeta[12]=close_calls;netmeta[13]=abort_calls;netmeta[14]=owner.rx_bytes;netmeta[15]=owner.rx_offset;netmeta[16]=tcp_offset;return 0;
 case 50:cp_screen_ip6_stop(&owner);cp_crypto_wipe(&owner,sizeof owner);tcp_bytes=tcp_offset=read_result=close_result=read_calls=close_calls=abort_calls=bad_read=0;tcp_state=2;lease=1;slot=2;read_limit=4096;return 0;
 case 51:return cp_screen_ip6_begin(&owner,epoch,slot,(uint32_t*)body,key,body,plain,capacity);
 }return ScreenBaseRun(op);}
