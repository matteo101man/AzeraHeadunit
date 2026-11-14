/* Explicit deterministic peer and IO fixtures; no real credentials. */
#include "control-cipher.h"
CP_CONTROL_CIPHER cipher;CP_PAIR_VERIFY pairing;CP_PAIR_IDENTITY identity;
uint8_t input[131106],read_key[32],write_key[32],controller_key[32];
uint32_t epoch=71,now=1000,input_bytes,consumed,token,amount,counter_low,counter_high;
const uint8_t*view;uint32_t view_bytes,view_token;
static uint32_t random_bytes(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(i+71);return 0;}
static uint32_t lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;static const uint8_t expected[]="phone";(void)u;if(n!=5)return 1;for(i=0;i<n;i++)if(id[i]!=expected[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return 0;}
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 0:return cp_cipher_begin(&cipher,epoch,read_key,write_key);
 case 1:return cp_cipher_feed(&cipher,epoch,input,input_bytes,&consumed,now);
 case 2:return cp_cipher_plain(&cipher,epoch,&view,&view_bytes,&view_token,now);
 case 3:return cp_cipher_consume(&cipher,epoch,token,now);
 case 4:return cp_cipher_seal(&cipher,epoch,input,input_bytes,now);
 case 5:return cp_cipher_output(&cipher,epoch,&view,&view_bytes,&view_token,now);
 case 6:return cp_cipher_advance(&cipher,epoch,token,amount,now);
 case 7:return cp_cipher_eof(&cipher,epoch,now);
 case 8:return cp_cipher_tick(&cipher,now);
 case 9:cp_cipher_stop(&cipher);return 0;
 case 10:return sizeof cipher;
 case 11:cipher.read_counter=cipher.write_counter=((uint64_t)counter_high<<32)|counter_low;return 0;
 case 12:cipher.next_token=0xffffffffu;return 0;
 case 13:for(i=0;i<sizeof cipher;i++)if((i<24||i>=32)&&((uint8_t*)&cipher)[i])return 0;return 1;
 case 14:return (uint32_t)(uintptr_t)cipher.wire;
 case 15:return (uint32_t)(uintptr_t)cipher.plain;
 case 16:return (uint32_t)(uintptr_t)cipher.output;
 case 20:cp_pair_verify_stop(&pairing);identity.id_bytes=12;for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);return cp_pair_verify_begin(&pairing,epoch,now);
 case 21:return cp_pair_verify_handle(&pairing,epoch,input,input_bytes,&identity,random_bytes,lookup,0,now);
 case 22:return cp_pair_verify_output(&pairing,epoch,&view,&view_bytes,&view_token,now);
 case 23:return cp_pair_verify_sent(&pairing,epoch,token,now);
 case 24:return cp_cipher_from_pair(&cipher,&pairing,epoch);
 }return 99;}
