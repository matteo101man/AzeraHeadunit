#define Run CoreRun
#include "control-channel-arm.c"
#undef Run
#include "event-ip6.h"
CP_EVENT_IP6 event;uint32_t lease=1,tcp_state=5,control_state=2,read_calls,write_calls,aborts,listens,unlistens,listener_live,listen_error,unlisten_error,bad_peer,close_error,write_max=7,wire_bytes,wire_offset,output_bytes,event_token,event_meta[32];uint8_t wire[140000],output[40000];
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return slot==1?control_state:tcp_state;}
uint32_t cp_ip6_tcp_peer(uint32_t slot,uint8_t*peer,uint16_t*port){uint32_t i;if((slot==1?control_state:tcp_state)!=2&&(slot==1?control_state:tcp_state)!=3)return 1;for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=slot==3&&bad_peer?2:1;*port=12345;return 0;}
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t slot){(void)listener;(void)port;(void)slot;listens++;if(listen_error)return listen_error;listener_live=1;tcp_state=5;return 0;}
uint32_t cp_ip6_tcp_unlisten(uint32_t listener){(void)listener;unlistens++;if(unlisten_error)return unlisten_error;listener_live=0;if(tcp_state==5)tcp_state=0;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){(void)slot;aborts++;tcp_state=listener_live?5:0;wire_bytes=wire_offset=0;}
uint32_t cp_ip6_tcp_close(uint32_t slot){(void)slot;if(close_error)return close_error;tcp_state=listener_live?5:0;return 0;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){uint32_t i,count=wire_bytes-wire_offset;(void)slot;read_calls++;if(count>cap)count=cap;if(count>17)count=17;for(i=0;i<count;i++)p[i]=wire[wire_offset+i];wire_offset+=count;*n=count;return count?0:1;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t n,uint32_t*used){uint32_t i;(void)slot;write_calls++;if(n>write_max)n=write_max;if(n>sizeof output-output_bytes)return 4;for(i=0;i<n;i++)output[output_bytes+i]=p[i];output_bytes+=n;*used=n;return n?0:1;}
static uint32_t erased(void){uint32_t i;const uint8_t*p=(const uint8_t*)&event.cipher,*t=(const uint8_t*)&event.cipher.next_token;for(i=0;i<sizeof event.cipher;i++)if(!(p+i>=t&&p+i<t+4)&&p[i])return 0;for(i=0;i<32;i++)if(event.read_key[i]||event.write_key[i])return 0;for(i=0;i<16;i++)if(event.peer[i])return 0;for(i=0;i<sizeof event.rx;i++)if(event.rx[i])return 0;return !event.active&&!event.control;}
uint32_t Run(uint32_t op){CP_EVENT_IP6_CONFIG cfg={2,3,1,45403,&lease};switch(op){
case 40:return cp_event_ip6_prepare(&event,&channel,epoch,&cfg,now);
case 41:return cp_event_ip6_commit(&event,epoch,now);
case 42:return cp_event_ip6_step(&event,now);
case 43:return cp_event_ip6_plain(&event,&view,&view_bytes,&view_token,now);
case 44:return cp_event_ip6_consume(&event,event_token,now);
case 45:return cp_event_ip6_send(&event,input,input_bytes,now);
case 46:cp_event_ip6_stop(&event);return 0;
case 47:return erased();
case 48:event_meta[0]=event.active;event_meta[1]=event.opened;event_meta[2]=event.owned;event_meta[3]=event.committed;event_meta[4]=event.started;event_meta[5]=event.closing;event_meta[6]=event.used;event_meta[7]=read_calls;event_meta[8]=write_calls;event_meta[9]=aborts;event_meta[10]=listens;event_meta[11]=unlistens;event_meta[12]=wire_offset;event_meta[13]=sizeof event;event_meta[14]=event.cipher.active;event_meta[15]=event.records;event_meta[16]=event.accepted;event_meta[17]=event.received;event_meta[18]=event.sent;event_meta[19]=event.error;event_meta[20]=output_bytes;event_meta[21]=event.cipher.tx_bytes;return 0;
case 50:unlisten_error=0;cp_event_ip6_stop(&event);cp_crypto_wipe(&event,sizeof event);lease=1;tcp_state=5;control_state=2;read_calls=write_calls=aborts=listens=unlistens=listener_live=listen_error=unlisten_error=bad_peer=close_error=wire_bytes=wire_offset=output_bytes=0;write_max=7;return 0;
}return CoreRun(op);}
