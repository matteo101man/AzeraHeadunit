#define Run CoreRun
#include "control-channel-arm.c"
#undef Run
#include "screen-setup.h"
CP_SCREEN_SETUP media;uint8_t screen_body[262144],screen_plain[262144],tcp_input[524288];
uint32_t lease=1,enabled=1,tcp_state=5,control_state=2,tcp_bytes,tcp_offset,reads,aborts,listens,unlistens,listener_live,listen_error,unlisten_error,bad_peer,media_token,media_meta[24];
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return slot==1?control_state:tcp_state;}
uint32_t cp_ip6_tcp_peer(uint32_t slot,uint8_t*peer,uint16_t*port){uint32_t i,state=slot==1?control_state:tcp_state;if(state!=2&&state!=3)return 1;for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=slot==2&&bad_peer?2:1;*port=12345;return 0;}
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t slot){(void)listener;(void)port;(void)slot;listens++;if(listen_error)return listen_error;listener_live=1;tcp_state=5;return 0;}
uint32_t cp_ip6_tcp_unlisten(uint32_t listener){(void)listener;unlistens++;if(unlisten_error)return unlisten_error;listener_live=0;if(tcp_state==5)tcp_state=0;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){(void)slot;aborts++;tcp_state=listener_live?5:0;tcp_bytes=tcp_offset=0;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*out,uint32_t cap,uint32_t*n){uint32_t i,count=tcp_bytes-tcp_offset;(void)slot;reads++;if(count>cap)count=cap;if(count>97)count=97;for(i=0;i<count;i++)out[i]=tcp_input[tcp_offset+i];tcp_offset+=count;*n=count;return count?0:1;}
uint32_t cp_ip6_tcp_close(uint32_t slot){(void)slot;tcp_state=listener_live?5:0;return 0;}
static uint32_t bind(void){CP_SCREEN_SETUP_CONFIG cfg={1,2,1,45400,&lease,screen_body,screen_plain,sizeof screen_body};return cp_screen_setup_bind(&media,&channel,epoch,&cfg);}
uint32_t Run(uint32_t op){uint32_t r,i;switch(op){
 case 0:r=CoreRun(0);return r?r:enabled?bind():0;
 case 40:return cp_screen_setup_step(&media,now);
 case 41:return cp_screen_setup_output(&media,&view,&view_bytes,&view_token,now);
 case 42:return cp_screen_setup_consume(&media,media_token,now);
 case 43:cp_screen_setup_stop(&media);return 0;
 case 44:media_meta[0]=media.bound;media_meta[1]=media.opened;media_meta[2]=media.prepared;media_meta[3]=media.committed;media_meta[4]=media.started;media_meta[5]=media.closing;media_meta[6]=media.final;media_meta[7]=media.error;media_meta[8]=media.ids.used;media_meta[9]=reads;media_meta[10]=aborts;media_meta[11]=listens;media_meta[12]=unlistens;media_meta[13]=listener_live;media_meta[14]=tcp_offset;media_meta[15]=sizeof media;media_meta[16]=channel.media_token;return 0;
 case 45:for(i=0;i<sizeof screen_body;i++)if(screen_body[i]||screen_plain[i])return 0;for(i=0;i<32;i++)if(media.key[i]||media.stream.protocol.key[i])return 0;return !media.opened&&!media.prepared&&!media.stream.active&&!media.stream.owned;
 case 46:return bind();
 case 50:listen_error=unlisten_error=0;cp_screen_setup_stop(&media);cp_crypto_wipe(&media,sizeof media);lease=enabled=1;tcp_state=5;control_state=2;tcp_bytes=tcp_offset=reads=aborts=listens=unlistens=listener_live=bad_peer=0;return 0;
 }return CoreRun(op);}
