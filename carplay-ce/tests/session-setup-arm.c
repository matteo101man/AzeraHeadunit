#define Run CoreRun
#include "control-channel-arm.c"
#undef Run
#include "session-setup.h"
CP_SESSION_SETUP session;uint8_t screen_body[262144],screen_plain[262144];uint32_t lease=1,enabled=1,states[4]={0,2,0,0},listeners[3],listen_error,unlisten_error,udp_error,udp_opened,udp_opens,udp_closes,udp_sends,tcp_reads,tcp_aborts,tcp_unlistens,session_meta[32];
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return states[slot];}
uint32_t cp_ip6_tcp_peer(uint32_t slot,uint8_t*peer,uint16_t*port){uint32_t i;if(states[slot]!=2&&states[slot]!=3)return 1;for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=1;*port=12345;return 0;}
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t slot){(void)port;if(listen_error)return listen_error;listeners[listener]=slot;states[slot]=5;return 0;}
uint32_t cp_ip6_tcp_unlisten(uint32_t listener){uint32_t slot=listeners[listener];tcp_unlistens++;if(unlisten_error)return unlisten_error;listeners[listener]=0;if(slot&&states[slot]==5)states[slot]=0;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){tcp_aborts++;states[slot]=0;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){(void)slot;(void)p;(void)cap;tcp_reads++;*n=0;return 1;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t n,uint32_t*used){(void)slot;(void)p;*used=n;return 0;}
uint32_t cp_ip6_tcp_close(uint32_t slot){states[slot]=0;return 0;}
uint32_t cp_ip6_udp_open(uint32_t slot,uint16_t port){(void)slot;(void)port;udp_opens++;if(udp_error)return udp_error;udp_opened=1;return 0;}
uint32_t cp_ip6_udp_close(uint32_t slot){(void)slot;udp_closes++;udp_opened=0;return 0;}
uint32_t cp_ip6_udp_send(uint32_t slot,const uint8_t*p,uint16_t port,const uint8_t*b,uint32_t n){(void)slot;(void)p;(void)port;(void)b;(void)n;udp_sends++;return 0;}
uint32_t cp_ip6_udp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n,uint8_t*peer,uint16_t*port){(void)slot;(void)p;(void)cap;(void)peer;(void)port;*n=0;return 1;}
static uint64_t ntp(void*u,uint32_t now){(void)u;(void)now;return UINT64_C(3890000000)<<32;}
static uint32_t bind(void){CP_SESSION_SETUP_CONFIG cfg={{1,2,1,45400,&lease,screen_body,screen_plain,sizeof screen_body},{2,3,1,45403,&lease},2,45401,ntp,0};return cp_session_setup_bind(&session,&channel,epoch,&cfg);}
static uint32_t erased(void){uint32_t i;for(i=0;i<32;i++)if(session.event.read_key[i]||session.event.write_key[i]||session.screen.key[i])return 0;for(i=0;i<sizeof session.timing.clock;i++)if(((uint8_t*)&session.timing.clock)[i])return 0;return !session.bound&&!session.control&&!session.timing.active&&!session.event.active&&!session.screen.bound;}
uint32_t Run(uint32_t op){uint32_t i,r;switch(op){
case 0:r=CoreRun(0);return r?r:enabled?bind():0;
case 40:return cp_session_setup_step(&session,now);
case 41:return erased();
case 42:return bind();
case 44:session_meta[0]=session.bound;session_meta[1]=session.prepared;session_meta[2]=session.committed;session_meta[3]=session.used;session_meta[4]=session.timing.active;session_meta[5]=session.timing.committed;session_meta[6]=session.event.active;session_meta[7]=session.event.committed;session_meta[8]=session.screen.prepared;session_meta[9]=session.screen.committed;session_meta[10]=udp_opens;session_meta[11]=udp_closes;session_meta[12]=listeners[2];session_meta[13]=listeners[1];session_meta[14]=udp_sends;session_meta[15]=session.closing;session_meta[16]=sizeof session;session_meta[17]=session.event.used;session_meta[18]=session.screen.ids.used;session_meta[19]=erased();session_meta[20]=channel.media_token;session_meta[21]=session.event.closing;session_meta[22]=session.screen.closing;session_meta[23]=channel.active;session_meta[24]=tcp_aborts;session_meta[25]=tcp_unlistens;return 0;
case 50:unlisten_error=0;cp_session_setup_stop(&session);cp_crypto_wipe(&session,sizeof session);lease=enabled=1;states[0]=states[2]=states[3]=0;states[1]=2;for(i=0;i<3;i++)listeners[i]=0;listen_error=udp_error=udp_opened=udp_opens=udp_closes=udp_sends=tcp_reads=tcp_aborts=tcp_unlistens=0;return 0;
}return CoreRun(op);}
