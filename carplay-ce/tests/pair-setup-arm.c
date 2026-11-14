/* Actual setup + persistent store + pair verifier; only disk/entropy are mocks. */
#include "pair-setup.h"
#include "pair-store.h"
CP_PAIR_SETUP owner;CP_PAIR_STORE store;CP_PAIR_VERIFY pair;
uint8_t disk[2][1280],entropy[48],request[8193],key[64],lookup_key[32],phone_key[32],alternate_key[32],verify_entropy[32],verify_keys[64];
uint32_t lengths[2]={0xffffffffu,0xffffffffu},random_fail,save_fail,write_fail,random_calls,save_calls,write_calls,request_bytes,epoch=71,now=1000,token,observed_bytes,observed_token;
const uint8_t*observed;CP_SETUP_CONFIG config;
static void copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static uint32_t rd(void*u,uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){(void)u;if(lengths[slot]==0xffffffffu)return CP_STORE_MISSING;*n=lengths[slot];copy(p,disk[slot],*n<cap?*n:cap);return 0;}
static uint32_t wr(void*u,uint32_t slot,const uint8_t*p,uint32_t n){(void)u;write_calls++;if(write_fail==1)return CP_STORE_IO;if(write_fail==2)n=53;lengths[slot]=n;copy(disk[slot],p,n);return write_fail?CP_STORE_IO:0;}
static uint32_t rng(void*u,uint8_t*p,uint32_t n){(void)u;random_calls++;copy(p,entropy,n);return random_fail;}
static uint32_t store_rng(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)p[i]=(uint8_t)(i+1);return 0;}
static uint32_t verify_rng(void*u,uint8_t*p,uint32_t n){(void)u;copy(p,verify_entropy,n);return 0;}
static uint32_t save(void*u,const uint8_t*id,uint32_t n,const uint8_t*public_key){save_calls++;if(save_fail)return 1;return cp_store_enroll(u,id,n,public_key);}
uint32_t Run(uint32_t op){uint32_t i,any=0;static const uint8_t code[]="3939",id[]="phone";switch(op){
 case 0:config.identity=&store.identity;config.code=code;config.code_bytes=4;config.random=rng;config.save=save;config.user=&store;return cp_setup_begin(&owner,epoch,&config,now);
 case 1:return cp_setup_handle(&owner,epoch,request,request_bytes,now);
 case 2:return cp_setup_output(&owner,epoch,&observed,&observed_bytes,&observed_token,now);
 case 3:return cp_setup_sent(&owner,epoch,token,now);
 case 4:return cp_setup_claim(&owner,epoch,key,now);
 case 5:return cp_setup_tick(&owner,now);
 case 6:cp_setup_stop(&owner);return 0;
 case 7:return sizeof(owner);
 case 8:for(i=(uint32_t)((uint8_t*)&owner.identity-(uint8_t*)&owner);i<(uint32_t)((uint8_t*)owner.output-(uint8_t*)&owner);i++)any|=((uint8_t*)&owner)[i];return !any;
 case 9:for(i=0;i<sizeof(owner);i++)if(i<16||i>=20)any|=((uint8_t*)&owner)[i];return !any;
 case 10:cp_store_stop(&store);return cp_store_provision(&store,rd,wr,0,store_rng);
 case 11:cp_store_stop(&store);return cp_store_load(&store,rd,wr,0);
 case 12:return cp_store_lookup(&store,id,5,lookup_key);
 case 13:return cp_store_enroll(&store,id,5,alternate_key);
 case 14:for(i=(uint32_t)((uint8_t*)&owner.identity-(uint8_t*)&owner);i<(uint32_t)((uint8_t*)owner.output-(uint8_t*)&owner);i++)if(i<(uint32_t)((uint8_t*)owner.session_key-(uint8_t*)&owner)||i>=(uint32_t)((uint8_t*)owner.session_key-(uint8_t*)&owner)+64)any|=((uint8_t*)&owner)[i];return !any;
 case 20:return cp_pair_verify_begin(&pair,epoch,now);
 case 21:return cp_pair_verify_handle(&pair,epoch,request,request_bytes,&store.identity,verify_rng,cp_store_lookup,&store,now);
 case 22:return cp_pair_verify_output(&pair,epoch,&observed,&observed_bytes,&observed_token,now);
 case 23:return cp_pair_verify_sent(&pair,epoch,token,now);
 case 24:return cp_pair_verify_claim_keys(&pair,epoch,verify_keys,verify_keys+32);
 case 25:cp_pair_verify_stop(&pair);return 0;
 case 30:return cp_setup_begin(&owner,epoch,&config,now);
 }return 99;}
