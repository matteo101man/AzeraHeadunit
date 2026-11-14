/* Reuse the TCP fixture, but use the production persistent store for trust. */
#define Run ChannelBaseRun
#include "control-channel-ip6-arm.c"
#undef Run
#include "pair-store.h"
CP_PAIR_STORE store;uint8_t disk[2][1280];uint32_t lengths[2]={0xffffffffu,0xffffffffu},save_fail,write_fail,save_calls,setup_random_calls,enroll_meta[12];
static uint32_t store_read(void*u,uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){(void)u;if(lengths[slot]==0xffffffffu)return CP_STORE_MISSING;*n=lengths[slot];copy(p,disk[slot],*n<cap?*n:cap);return 0;}
static uint32_t store_write(void*u,uint32_t slot,const uint8_t*p,uint32_t n){(void)u;if(write_fail==1)return CP_STORE_IO;if(write_fail==2)n=53;lengths[slot]=n;copy(disk[slot],p,n);return write_fail?CP_STORE_IO:0;}
static uint32_t store_random(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)p[i]=(uint8_t)(i+1);return 0;}
static uint32_t setup_random(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;setup_random_calls++;for(i=0;i<n;i++)p[i]=(uint8_t)i;return 0;}
static uint32_t save_phone(void*u,const uint8_t*id,uint32_t n,const uint8_t*key){save_calls++;return save_fail?1:cp_store_enroll(u,id,n,key);}
static uint32_t enable(uint32_t mismatch){CP_SETUP_CONFIG cfg;CP_PAIR_IDENTITY other=store.identity;static const uint8_t code[]="3939";if(mismatch)other.seed[0]^=1;cfg=(CP_SETUP_CONFIG){&other,code,4,setup_random,save_phone,&store};return cp_channel_ip6_enroll(&connection,&cfg,now);}

#ifndef ENROLL_ENTRY
#define ENROLL_ENTRY Run
#endif
uint32_t ENROLL_ENTRY(uint32_t op){uint32_t i,any=0;CP_CHANNEL_CONFIG cfg;const uint8_t*p,*a,*b,*c,*d;static const uint8_t phone[]="phone";switch(op){
 case 0:cfg=(CP_CHANNEL_CONFIG){&profile,&store.identity,random_bytes,cp_store_lookup,&store};return cp_channel_ip6_begin(&connection,epoch,1,&lease,&cfg);
 case 9:if(connection.active||connection.owned||connection.lease)return 0;p=(const uint8_t*)&connection.protocol;a=(const uint8_t*)&connection.protocol.next_token;b=(const uint8_t*)&connection.protocol.pair.next_token;c=(const uint8_t*)&connection.protocol.cipher.next_token;d=(const uint8_t*)&connection.protocol.setup.next_token;
  for(i=0;i<sizeof(connection.protocol);i++)if(!((p+i>=a&&p+i<a+4)||(p+i>=b&&p+i<b+4)||(p+i>=c&&p+i<c+4)||(p+i>=d&&p+i<d+4)))any|=p[i];for(i=0;i<sizeof connection.rx;i++)any|=connection.rx[i];return !any;
 case 30:cp_store_stop(&store);return cp_store_provision(&store,store_read,store_write,0,store_random);
 case 31:return enable(0);
 case 32:return cp_store_lookup(&store,phone,5,controller_key);
 case 33:enroll_meta[0]=connection.protocol.setup.state;enroll_meta[1]=connection.protocol.setup_token;enroll_meta[2]=connection.protocol.encrypted;enroll_meta[3]=connection.enrollments;enroll_meta[4]=connection.protocol.enrollments;enroll_meta[5]=save_calls;enroll_meta[6]=store.active;enroll_meta[7]=connection.requests;enroll_meta[8]=connection.responses;enroll_meta[9]=connection.rx_bytes-connection.rx_offset;enroll_meta[10]=connection.protocol.setup.epoch;enroll_meta[11]=store.generation;return 0;
 case 34:return cp_store_remove(&store,phone,5);
 case 35:cp_store_stop(&store);return cp_store_load(&store,store_read,store_write,0);
 case 36:return enable(1);
 }return ChannelBaseRun(op);}
