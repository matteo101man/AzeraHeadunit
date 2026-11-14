/* Deterministic synchronous RNG and existing-pair lookup fixtures. */
#include "pair-verify.h"
CP_PAIR_VERIFY owner;CP_PAIR_IDENTITY identity;
uint8_t request[8193],random_seed[32],controller_key[32],read_key[32],write_key[32];
uint32_t epoch=41,now=1000,request_bytes,token,random_fail,lookup_fail,random_calls,lookup_calls,observed_bytes,observed_token;
const uint8_t*observed;
static uint32_t random_bytes(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;random_calls++;for(i=0;i<n;i++)out[i]=random_seed[i];return random_fail;}
static uint32_t lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;static const uint8_t expected[]="phone-controller";(void)u;lookup_calls++;if(n!=sizeof expected-1)return 1;for(i=0;i<n;i++)if(id[i]!=expected[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return lookup_fail;}
uint32_t Run(uint32_t op){switch(op){
 case 0:return cp_pair_verify_begin(&owner,epoch,now);
 case 1:return cp_pair_verify_handle(&owner,epoch,request,request_bytes,&identity,random_bytes,lookup,0,now);
 case 2:return cp_pair_verify_output(&owner,epoch,&observed,&observed_bytes,&observed_token,now);
 case 3:return cp_pair_verify_sent(&owner,epoch,token,now);
 case 4:return cp_pair_verify_keys(&owner,epoch,read_key,write_key);
 case 5:return cp_pair_verify_tick(&owner,now);
 case 6:cp_pair_verify_stop(&owner);return 0;
 case 7:return sizeof(owner);
 case 8:return (uint32_t)(uintptr_t)owner.transcript;
 case 9:return (uint32_t)(uintptr_t)&owner.scratch;
 }return 99;}
