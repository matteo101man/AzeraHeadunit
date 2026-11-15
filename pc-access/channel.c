/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "channel.h"
#include "../carplay-ce/crypto.h"
static void pc_copy(void*d,const void*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)((uint8_t*)d)[i]=((const uint8_t*)s)[i];}
static void pc_le(uint8_t*p,uint64_t n,uint32_t bytes){uint32_t i;for(i=0;i<bytes;i++)p[i]=(uint8_t)(n>>(i*8));}
static uint64_t pc_number(const uint8_t*p,uint32_t n){uint64_t r=0;uint32_t i;for(i=0;i<n;i++)r|=(uint64_t)p[i]<<(i*8);return r;}
void azpc_channel_stop(AZPC_CHANNEL*c){if(c)cp_crypto_wipe(c,sizeof *c);}
uint32_t azpc_proof(uint8_t*out,const uint8_t*key,const uint8_t*t,uint32_t pc){uint8_t b[73];if(!out||!key||!t||pc>1)return 1;pc_copy(b,t,72);b[72]=(uint8_t)(pc?'P':'C');return cp_crypto_hmac(out,key,32,b,sizeof b);}
uint32_t azpc_channel_begin(AZPC_CHANNEL*c,const uint8_t*key,const uint8_t*t,const uint8_t*proof,uint32_t pc){uint8_t expected[64],a[32],b[32];uint32_t i,diff=0,r=1;static const uint8_t magic[]="AZPC0001",ce[]="AZPC CE to PC v1",host[]="AZPC PC to CE v1";
 if(!c)return 1;azpc_channel_stop(c);if(!key||!t||!proof||pc>1)return 1;for(i=0;i<8;i++)diff|=t[i]^magic[i];
 if(azpc_proof(expected,key,t,!pc))goto done;for(i=0;i<64;i++)diff|=expected[i]^proof[i];if(diff)goto done;
 if(cp_crypto_hkdf32(a,key,32,t,72,ce,sizeof ce-1)||cp_crypto_hkdf32(b,key,32,t,72,host,sizeof host-1))goto done;
 pc_copy(c->tx,pc?b:a,32);pc_copy(c->rx,pc?a:b,32);c->ready=1;r=0;
done:cp_crypto_wipe(expected,sizeof expected);cp_crypto_wipe(a,sizeof a);cp_crypto_wipe(b,sizeof b);return r;
}
uint32_t azpc_seal(AZPC_CHANNEL*c,uint8_t*out,uint32_t*n,const uint8_t*p,uint32_t bytes){uint8_t nonce[12]={0};uint32_t written=0;if(n)*n=0;
 if(!c||!out||!n||!p||!c->ready||bytes>AZPC_FRAME_MAX||c->sent==UINT64_MAX)goto bad;
 pc_le(out,bytes,4);pc_le(out+4,c->sent,8);pc_le(nonce+4,c->sent,8);
 if(cp_crypto_seal(out+12,bytes+16,&written,c->tx,nonce,out,12,p,bytes))goto bad;
 *n=12+written;c->sent++;return 0;
bad:azpc_channel_stop(c);return 1;
}
uint32_t azpc_open(AZPC_CHANNEL*c,uint8_t*out,uint32_t*n,const uint8_t*f,uint32_t bytes){uint8_t nonce[12]={0};uint32_t len;if(n)*n=0;
 if(!c||!out||!n||!f||!c->ready||bytes<28||bytes>AZPC_FRAME_MAX+28||c->received==UINT64_MAX)goto bad;
 len=(uint32_t)pc_number(f,4);if(len>AZPC_FRAME_MAX||bytes!=len+28||pc_number(f+4,8)!=c->received)goto bad;
 pc_le(nonce+4,c->received,8);if(cp_crypto_open(out,len,n,c->rx,nonce,f,12,f+12,len+16))goto bad;c->received++;return 0;
bad:if(out)cp_crypto_wipe(out,AZPC_FRAME_MAX);azpc_channel_stop(c);return 1;
}
