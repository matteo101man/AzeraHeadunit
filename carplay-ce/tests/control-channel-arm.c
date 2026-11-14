/* Deterministic pairing/storage and byte-stream fixtures only. */
#include "control-channel.h"
CP_CONTROL_CHANNEL channel;static CP_PAIR_IDENTITY identity;
static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
uint8_t input[141000],controller_key[32];
uint32_t epoch=71,now=1000,input_bytes,consumed,token,amount,no_identity,no_random,random_fail,lookup_fail;
const uint8_t*view;uint32_t view_bytes,view_token,meta[16];
static uint32_t random_bytes(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(i+71);return random_fail;}
static uint32_t lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return lookup_fail;}
uint32_t Run(uint32_t op){uint32_t i,a,b,c,error,nonzero=0;CP_CHANNEL_CONFIG cfg;switch(op){
 case 0:identity.id_bytes=12;for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);cfg=(CP_CHANNEL_CONFIG){&profile,no_identity?0:&identity,no_random?0:random_bytes,lookup,(void*)0x5555};return cp_channel_begin(&channel,epoch,&cfg);
 case 1:return cp_channel_feed(&channel,epoch,input,input_bytes,&consumed,now);
 case 2:return cp_channel_output(&channel,epoch,&view,&view_bytes,&view_token,now);
 case 3:return cp_channel_advance(&channel,epoch,token,amount,now);
 case 4:return cp_channel_eof(&channel,epoch,now);
 case 5:return cp_channel_tick(&channel,now);
 case 6:cp_channel_stop(&channel);return 0;
 case 7:return sizeof channel;
 case 8:a=channel.next_token;b=channel.pair.next_token;c=channel.cipher.next_token;error=channel.error;channel.next_token=channel.pair.next_token=channel.cipher.next_token=channel.error=0;for(i=0;i<sizeof channel;i++)nonzero|=((uint8_t*)&channel)[i];channel.next_token=a;channel.pair.next_token=b;channel.cipher.next_token=c;channel.error=error;return !nonzero;
 case 20:meta[0]=channel.active;meta[1]=channel.error;meta[2]=channel.epoch;meta[3]=channel.encrypted;meta[4]=channel.requests;meta[5]=channel.responses;meta[6]=channel.upgrades;meta[7]=channel.pair.state;meta[8]=channel.cipher.active;meta[9]=channel.pair_token;meta[10]=channel.response.bytes;meta[11]=channel.token;meta[12]=channel.cipher.rx_ready;meta[13]=channel.plain_offset;meta[14]=channel.pending_plain;meta[15]=channel.stream.bytes;return 0;
 /* Synthetic large backend response, built by the real response encoder.
  * No fake large-response endpoint is added to production dispatch. */
 case 30:return cp_rtsp_response(&channel.response,channel.stream.data,channel.stream.view.bytes,200,0,0,input,input_bytes);
 case 31:channel.next_token=0xffffffffu;return 0;
 }return 99;}
