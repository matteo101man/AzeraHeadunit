#include "audio-receiver.h"
static CP_AUDIO_JITTER test_jitter;
uint32_t jitter_ms;
uint32_t jitter_bytes=sizeof test_jitter;
#define Run CoreRun
/* Deterministic pairing/storage and byte-stream fixtures only. */
#include "control-channel.h"
CP_CHANNEL_IP6 connection;
#define channel connection.protocol
extern uint32_t lease,states[4];static CP_PAIR_IDENTITY identity;
static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
uint8_t input[141000],controller_key[32];
uint32_t epoch=71,now=1000,input_bytes,consumed,token,amount,no_identity,no_random,random_fail,lookup_fail;
const uint8_t*view;uint32_t view_bytes,view_token,meta[16];
static uint32_t random_bytes(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(i+71);return random_fail;}
static uint32_t lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return lookup_fail;}
uint32_t Run(uint32_t op){uint32_t i,a,b,c,error,nonzero=0;CP_CHANNEL_CONFIG cfg;switch(op){
 case 0:identity.id_bytes=12;for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);cfg=(CP_CHANNEL_CONFIG){&profile,no_identity?0:&identity,no_random?0:random_bytes,lookup,(void*)0x5555};states[1]=2;return cp_channel_ip6_begin(&connection,epoch,1,&lease,&cfg);
 case 1:return cp_channel_feed(&channel,epoch,input,input_bytes,&consumed,now);
 case 2:return cp_channel_output(&channel,epoch,&view,&view_bytes,&view_token,now);
 case 3:return cp_channel_advance(&channel,epoch,token,amount,now);
 case 4:return cp_channel_eof(&channel,epoch,now);
 case 5:return cp_channel_tick(&channel,now);
 case 6:cp_channel_ip6_stop(&connection);return 0;
 case 7:return sizeof channel;
 case 8:a=channel.next_token;b=channel.pair.next_token;c=channel.cipher.next_token;error=channel.error;channel.next_token=channel.pair.next_token=channel.cipher.next_token=channel.error=0;for(i=0;i<sizeof channel;i++)nonzero|=((uint8_t*)&channel)[i];channel.next_token=a;channel.pair.next_token=b;channel.cipher.next_token=c;channel.error=error;return !nonzero;
 case 20:meta[0]=channel.active;meta[1]=channel.error;meta[2]=channel.epoch;meta[3]=channel.encrypted;meta[4]=channel.requests;meta[5]=channel.responses;meta[6]=channel.upgrades;meta[7]=channel.pair.state;meta[8]=channel.cipher.active;meta[9]=channel.pair_token;meta[10]=channel.response.bytes;meta[11]=channel.token;meta[12]=channel.cipher.rx_ready;meta[13]=channel.plain_offset;meta[14]=channel.pending_plain;meta[15]=channel.stream.bytes;return 0;
 /* Synthetic large backend response, built by the real response encoder.
  * No fake large-response endpoint is added to production dispatch. */
 case 30:return cp_rtsp_response(&channel.response,channel.stream.data,channel.stream.view.bytes,200,0,0,input,input_bytes);
 case 31:channel.next_token=0xffffffffu;return 0;
 }return 99;}

#undef Run
#include "audio-session.h"
CP_AUDIO_SESSION audio_session;uint8_t audio_plain[1416];uint32_t input_lease=11,fail_audio=0,audio_close_error=0,audio_read_error=0,udp_slots[4],udp_queued,audio_input_bytes,audio_from_port=7001,audio_bad_peer;uint8_t audio_input[1452];const uint8_t*audio_view;uint32_t audio_bytes,audio_token,audio_meta[32];
CP_SESSION_SETUP session;uint8_t screen_body[262144],screen_plain[262144];uint32_t lease=1,enabled=1,states[4]={0,2,0,0},listeners[3],listen_error,unlisten_error,udp_error,udp_opened,udp_opens,udp_closes,udp_sends,tcp_reads,tcp_aborts,tcp_unlistens,session_meta[32];
CP_AUDIO_RECEIVER receiver;uint32_t output_lease=13,wave_fail,wave_counts[6],receiver_meta[32],tcp_in_at,tcp_in_bytes,tcp_out_bytes,tcp_budget=32768;uint8_t tcp_input[32768],tcp_output[32768];
static uint32_t wave_open(uint32_t*h,uint32_t device,const CP_AUDIO_WAVE_FORMAT*f,void*cb,void*owner){(void)device;(void)f;(void)cb;(void)owner;wave_counts[0]++;*h=88;return wave_fail==1?9:0;}
static uint32_t wave_prepare(uint32_t h,CP_AUDIO_WAVE_HEADER*p){(void)h;wave_counts[1]++;if(wave_fail==2)return 9;p->flags|=2;return 0;}
static uint32_t wave_write(uint32_t h,CP_AUDIO_WAVE_HEADER*p){(void)h;(void)p;wave_counts[2]++;return wave_fail==3?9:0;}
static uint32_t wave_unprepare(uint32_t h,CP_AUDIO_WAVE_HEADER*p){(void)h;wave_counts[3]++;if(wave_fail==4)return 9;p->flags&=~2u;return 0;}
static uint32_t wave_reset(uint32_t h){(void)h;wave_counts[4]++;return wave_fail==5?9:0;}
static uint32_t wave_close(uint32_t h){(void)h;wave_counts[5]++;return wave_fail==6?9:0;}
static const CP_AUDIO_WAVE_API wave_api={wave_open,wave_prepare,wave_write,wave_unprepare,wave_reset,wave_close};
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return states[slot];}
uint32_t cp_ip6_tcp_peer(uint32_t slot,uint8_t*peer,uint16_t*port){uint32_t i;if(states[slot]!=2&&states[slot]!=3)return 1;for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=1;*port=12345;return 0;}
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t slot){(void)port;if(listen_error)return listen_error;listeners[listener]=slot;states[slot]=5;return 0;}
uint32_t cp_ip6_tcp_unlisten(uint32_t listener){uint32_t slot=listeners[listener];tcp_unlistens++;if(unlisten_error)return unlisten_error;listeners[listener]=0;if(slot&&states[slot]==5)states[slot]=0;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){tcp_aborts++;states[slot]=0;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){uint32_t i;tcp_reads++;*n=0;if(slot!=1||tcp_in_at==tcp_in_bytes)return 1;*n=tcp_in_bytes-tcp_in_at;if(*n>cap)*n=cap;for(i=0;i<*n;i++)p[i]=tcp_input[tcp_in_at++];return 0;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t n,uint32_t*used){uint32_t i;*used=0;if(slot!=1)return 0;if(n>tcp_budget)n=tcp_budget;if(n>32768-tcp_out_bytes)return 4;for(i=0;i<n;i++)tcp_output[tcp_out_bytes++]=p[i];tcp_budget-=n;*used=n;return n?0:1;}
uint32_t cp_ip6_tcp_close(uint32_t slot){states[slot]=0;return 0;}
uint32_t cp_ip6_udp_open(uint32_t slot,uint16_t port){udp_opens++;if(udp_error||(fail_audio&&slot==1))return 1;if(slot>=4||udp_slots[slot])return 2;udp_slots[slot]=port;udp_opened=1;return 0;}
uint32_t cp_ip6_udp_close(uint32_t slot){udp_closes++;if(audio_close_error&&slot==1)return 1;udp_slots[slot]=0;udp_opened=0;if(slot==0)udp_queued=0;return 0;}
uint32_t cp_ip6_udp_send(uint32_t slot,const uint8_t*p,uint16_t port,const uint8_t*b,uint32_t n){(void)slot;(void)p;(void)port;(void)b;(void)n;udp_sends++;return 0;}
uint32_t cp_ip6_udp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n,uint8_t*peer,uint16_t*port){uint32_t i;*n=0;if(slot==1&&audio_read_error)return 4;if(slot!=0||!udp_queued)return 1;if(cap<audio_input_bytes)return 3;for(i=0;i<audio_input_bytes;i++)p[i]=audio_input[i];for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=audio_bad_peer?2:1;*n=audio_input_bytes;*port=audio_from_port;udp_queued=0;return 0;}
static uint64_t ntp(void*u,uint32_t now){(void)u;(void)now;return UINT64_C(3890000000)<<32;}
static uint32_t bind(void){CP_SESSION_SETUP_CONFIG cfg={{1,2,1,45400,&lease,screen_body,screen_plain,sizeof screen_body},{2,3,1,45403,&lease},2,45401,ntp,0};CP_AUDIO_SESSION_CONFIG ac={0,1,45500,45501,&input_lease,audio_plain,sizeof audio_plain};CP_AUDIO_RECEIVER_CONFIG rc={&wave_api,&output_lease,1,jitter_ms?&test_jitter:0,jitter_ms};return cp_audio_receiver_bind(&receiver,&audio_session,&session,&channel,epoch,&cfg,&ac,&rc);}
static uint32_t erased(void){uint32_t i;for(i=0;i<32;i++)if(session.event.read_key[i]||session.event.write_key[i]||session.screen.key[i])return 0;for(i=0;i<sizeof session.timing.clock;i++)if(((uint8_t*)&session.timing.clock)[i])return 0;return !session.bound&&!session.control&&!session.timing.active&&!session.event.active&&!session.screen.bound;}
static uint32_t SessionRun(uint32_t op){uint32_t i,r;switch(op){
case 0:r=CoreRun(0);return r?r:enabled?bind():0;
case 40:return cp_audio_receiver_step(&receiver,now);
case 41:return erased();
case 42:return bind();
case 44:session_meta[0]=session.bound;session_meta[1]=session.prepared;session_meta[2]=session.committed;session_meta[3]=session.used;session_meta[4]=session.timing.active;session_meta[5]=session.timing.committed;session_meta[6]=session.event.active;session_meta[7]=session.event.committed;session_meta[8]=session.screen.prepared;session_meta[9]=session.screen.committed;session_meta[10]=udp_opens;session_meta[11]=udp_closes;session_meta[12]=listeners[2];session_meta[13]=listeners[1];session_meta[14]=udp_sends;session_meta[15]=session.closing;session_meta[16]=sizeof session;session_meta[17]=session.event.used;session_meta[18]=session.screen.ids.used;session_meta[19]=erased();session_meta[20]=channel.media_token;session_meta[21]=session.event.closing;session_meta[22]=session.screen.closing;session_meta[23]=channel.active;session_meta[24]=tcp_aborts;session_meta[25]=tcp_unlistens;return 0;
case 50:wave_fail=0;cp_audio_receiver_stop(&receiver);cp_crypto_wipe(&receiver,sizeof receiver);for(i=0;i<6;i++)wave_counts[i]=0;tcp_in_at=tcp_in_bytes=tcp_out_bytes=0;tcp_budget=32768;output_lease=13;unlisten_error=audio_close_error=audio_read_error=0;cp_audio_session_stop(&audio_session);cp_crypto_wipe(&audio_session,sizeof audio_session);for(i=0;i<4;i++)udp_slots[i]=0;udp_queued=audio_input_bytes=audio_bad_peer=fail_audio=0;input_lease=11;audio_from_port=7001;cp_session_setup_stop(&session);cp_crypto_wipe(&session,sizeof session);lease=enabled=1;states[0]=states[2]=states[3]=0;states[1]=2;for(i=0;i<3;i++)listeners[i]=0;listen_error=udp_error=udp_opened=udp_opens=udp_closes=udp_sends=tcp_reads=tcp_aborts=tcp_unlistens=0;return 0;
}return CoreRun(op);}

static uint32_t AudioRun(uint32_t op){uint32_t i;switch(op){
case 60:return cp_session_setup_recorded(&session);
case 61:return cp_audio_ip6_output(&audio_session.audio,epoch,&audio_view,&audio_bytes,&audio_token,now);
case 62:return cp_audio_ip6_consume(&audio_session.audio,epoch,audio_token,now);
case 63:audio_meta[0]=audio_session.bound;audio_meta[1]=audio_session.closing;audio_meta[2]=audio_session.prepared;audio_meta[3]=audio_session.audio.active;audio_meta[4]=audio_session.audio.owned;audio_meta[5]=audio_session.audio.committed;audio_meta[6]=audio_session.audio.recorded;audio_meta[7]=session.screen.ids.used;audio_meta[8]=session.prepared;audio_meta[9]=session.committed;audio_meta[10]=session.screen.prepared;audio_meta[11]=session.screen.committed;audio_meta[12]=session.used;audio_meta[13]=audio_session.audio.closing;audio_meta[14]=sizeof audio_session;audio_meta[15]=audio_session.audio.stream.next_token;audio_meta[16]=audio_session.audio.dropped;audio_meta[17]=audio_session.error;for(i=0;i<4;i++)audio_meta[18+i]=udp_slots[i];audio_meta[22]=audio_session.audio.config.phone_port;return 0;
case 64:for(i=0;i<sizeof audio_plain;i++)if(audio_plain[i])return 0;for(i=0;i<32;i++)if(audio_session.audio.stream.read_key[i]||audio_session.audio.stream.write_key[i])return 0;return !audio_session.audio.active&&!audio_session.audio.queued;
case 65:lease++;return 0;
case 66:channel.encrypted=0;return 0;
case 67:return cp_audio_ip6_send(&audio_session.audio,epoch,audio_plain,640,320,now);
}return SessionRun(op);}

uint32_t Run(uint32_t op){uint32_t i;switch(op){
case 70:return cp_channel_ip6_step_gated(&connection,now,cp_audio_receiver_output_ready,&receiver);
case 72:for(i=0;i<4;i++)if(receiver.playback.buffers[i].phase==3){receiver.playback.buffers[i].header.flags|=1;cp_audio_play_callback(88,0x3bd,&receiver.playback,(uint32_t)&receiver.playback.buffers[i].header,0);}return 0;
case 73:output_lease=0;return 0;
case 74:cp_audio_receiver_stop(&receiver);return 0;
case 75:receiver_meta[0]=receiver.bound;receiver_meta[1]=receiver.closing;receiver_meta[2]=receiver.pending_token;receiver_meta[3]=receiver.playback.active;receiver_meta[4]=receiver.playback.warming;receiver_meta[5]=cp_audio_receiver_output_ready(&receiver);receiver_meta[6]=receiver.submitted;receiver_meta[7]=receiver.error;receiver_meta[8]=receiver.playback.wave;receiver_meta[9]=receiver.playback.closing;receiver_meta[10]=receiver.playback.driver_error;receiver_meta[11]=sizeof receiver;for(i=0;i<4;i++){receiver_meta[12+i]=receiver.playback.buffers[i].phase;receiver_meta[16+i]=(uint32_t)receiver.playback.buffers[i].data;}receiver_meta[20]=audio_session.audio.expired;receiver_meta[21]=connection.active;receiver_meta[22]=session.committed;return 0;
case 76:return cp_channel_ip6_step(&connection,now);
}return AudioRun(op);}
