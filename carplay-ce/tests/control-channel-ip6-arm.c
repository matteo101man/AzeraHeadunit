/* Production adapter with explicit accepted-slot, lease and TCP queue fixtures. */
#include "control-channel-ip6.h"
CP_CHANNEL_IP6 connection;static CP_PAIR_IDENTITY identity;
static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
uint8_t input[32768],output[32768],controller_key[32];
uint32_t epoch=71,now=1000,lease=1,state=CP_TCP_CONNECTED,in_at,in_bytes,out_bytes,read_limit=1024,write_limit=1024,write_budget=32768,read_error,write_error,close_wait,aborts,closes,meta[16],missing_info;
static void copy(uint8_t*d,const uint8_t*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)d[i]=s[i];}
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return slot==1?state:CP_TCP_UNUSED;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){uint32_t count;*n=0;if(slot!=1||read_error)return CP_IP6_ERROR;count=in_bytes-in_at;if(count>cap)count=cap;if(count>read_limit)count=read_limit;copy(p,input+in_at,count);in_at+=count;*n=count;return count?CP_IP6_OK:CP_IP6_WAIT;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t bytes,uint32_t*n){*n=0;if(slot!=1||write_error)return CP_IP6_ERROR;if(bytes>write_limit)bytes=write_limit;if(bytes>write_budget)bytes=write_budget;if(bytes>sizeof output-out_bytes)return CP_IP6_ERROR;copy(output+out_bytes,p,bytes);out_bytes+=bytes;write_budget-=bytes;*n=bytes;return bytes?CP_IP6_OK:CP_IP6_WAIT;}
uint32_t cp_ip6_tcp_close(uint32_t slot){if(slot!=1)return CP_IP6_ERROR;closes++;if(close_wait)return CP_IP6_WAIT;state=CP_TCP_LISTENING;return CP_IP6_OK;}
void cp_ip6_tcp_abort(uint32_t slot){if(slot==1){aborts++;state=CP_TCP_LISTENING;}}
static uint32_t random_bytes(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(i+71);return 0;}
static uint32_t lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;copy(out,controller_key,32);return 0;}
uint32_t Run(uint32_t op){uint32_t i,a,b,c,nonzero=0;CP_CHANNEL_CONFIG cfg;switch(op){
 case 0:identity.id_bytes=12;for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);cfg=(CP_CHANNEL_CONFIG){missing_info?0:&profile,&identity,random_bytes,lookup,0};return cp_channel_ip6_begin(&connection,epoch,1,&lease,&cfg);
 case 1:return cp_channel_ip6_step(&connection,now);
 case 2:cp_channel_ip6_stop(&connection);return 0;
 case 3:lease++;return 0;
 case 4:state=CP_TCP_EOF;return 0;
 case 5:state=CP_TCP_CONNECTED;return 0;
 case 8:return sizeof connection;
 case 9:if(connection.active||connection.owned||connection.lease)return 0;for(i=0;i<sizeof connection.rx;i++)nonzero|=connection.rx[i];a=connection.protocol.next_token;b=connection.protocol.pair.next_token;c=connection.protocol.cipher.next_token;connection.protocol.next_token=connection.protocol.pair.next_token=connection.protocol.cipher.next_token=0;for(i=0;i<sizeof connection.protocol;i++)nonzero|=((uint8_t*)&connection.protocol)[i];connection.protocol.next_token=a;connection.protocol.pair.next_token=b;connection.protocol.cipher.next_token=c;return !nonzero;
 case 20:meta[0]=connection.active;meta[1]=connection.error;meta[2]=connection.lease!=0;meta[3]=connection.protocol.encrypted;meta[4]=connection.rx_bytes-connection.rx_offset;meta[5]=connection.sent;meta[6]=connection.received;meta[7]=connection.requests;meta[8]=connection.responses;meta[9]=connection.upgrades;meta[10]=connection.protocol.pair.state;meta[11]=aborts;meta[12]=closes;meta[13]=in_at;meta[14]=out_bytes;meta[15]=connection.protocol.epoch;return 0;
 }return 99;}
