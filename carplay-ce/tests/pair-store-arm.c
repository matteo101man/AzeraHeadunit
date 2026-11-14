/* Fault-injected persistence and ROM API fixtures; never real credentials. */
#include "pair-store.h"
#include "ce-pair-store.h"
CP_PAIR_STORE store;CP_CE_PAIR_STORE ce;CP_PAIR_VERIFY pair;
uint8_t disk[2][1281],random_seed[48],id[97],key[32],out[1281],request[8192],read_key[32],write_key[32];
uint32_t lengths[2]={0xffffffffu,0xffffffffu},id_bytes=5,write_fail,read_fail,random_fail,read_calls,write_calls,random_calls;
uint32_t epoch=71,now=1000,request_bytes,observed_bytes,observed_token,token;const uint8_t*observed;
static void copy(uint8_t*d,const uint8_t*s,uint32_t n){while(n--)*d++=*s++;}
static uint32_t rd(void*u,uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){uint32_t len;(void)u;read_calls++;if(read_fail==slot+1)return CP_STORE_IO;len=lengths[slot];if(len==0xffffffffu)return CP_STORE_MISSING;copy(p,disk[slot],len<cap?len:cap);*n=len;return 0;}
static uint32_t wr(void*u,uint32_t slot,const uint8_t*p,uint32_t n){(void)u;write_calls++;if(write_fail==1)return CP_STORE_IO;if(write_fail==2)n=53;copy(disk[slot],p,n);lengths[slot]=n;return write_fail?CP_STORE_IO:0;}
static uint32_t rng(void*u,uint8_t*p,uint32_t n){(void)u;random_calls++;copy(p,random_seed,n);return random_fail;}
uint32_t api_chunk,api_open_fail,api_read_fail,api_write_fail,api_flush_fail,api_close_fail,api_rng_fail,api_live,api_closes,api_flushes,api_position,api_cap=1280;
void* CreateFileW(const uint16_t*p,uint32_t access,uint32_t share,void*a,uint32_t disposition,uint32_t flags,void*b){uint32_t slot=0,i=0;(void)share;(void)a;(void)flags;(void)b;while(p[i]){if(p[i]=='-'&&p[i+1]=='b')slot=1;i++;}if(api_open_fail||api_live)return (void*)0xffffffffu;if(access==0x80000000u&&lengths[slot]==0xffffffffu)return (void*)0xffffffffu;if(disposition==2)lengths[slot]=0;api_position=0;api_live=slot+1;return (void*)(uintptr_t)api_live;}
int ReadFile(void*f,void*p,uint32_t n,uint32_t*got,void*o){uint32_t slot=(uint32_t)(uintptr_t)f-1,left=lengths[slot]-api_position;(void)o;*got=0;if(api_read_fail)return 0;if(n>left)n=left;if(api_chunk&&n>api_chunk)n=api_chunk;copy(p,disk[slot]+api_position,n);api_position+=n;*got=n;return 1;}
int WriteFile(void*f,const void*p,uint32_t n,uint32_t*wrote,void*o){uint32_t slot=(uint32_t)(uintptr_t)f-1;(void)o;*wrote=0;if(api_write_fail)return 0;if(api_chunk&&n>api_chunk)n=api_chunk;if(api_position+n>1281)return 0;copy(disk[slot]+api_position,p,n);api_position+=n;lengths[slot]=api_position;*wrote=n;return 1;}
int FlushFileBuffers(void*f){(void)f;api_flushes++;return !api_flush_fail;}
int CloseHandle(void*f){(void)f;api_closes++;if(api_close_fail)return 0;api_live=0;return 1;}
uint32_t GetLastError(void){if(api_open_fail)return api_open_fail;if(!api_live)return 2;return 5;}
int CeGenRandom(uint32_t n,void*p){uint32_t i;for(i=0;i<n;i++)((uint8_t*)p)[i]=(uint8_t)(i+17);return !api_rng_fail;}
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 0:return cp_store_load(&store,rd,wr,0);
 case 1:return cp_store_provision(&store,rd,wr,0,rng);
 case 2:return cp_store_enroll(&store,id,id_bytes,key);
 case 3:return cp_store_remove(&store,id,id_bytes);
 case 4:return cp_store_lookup(&store,id,id_bytes,out);
 case 5:cp_store_stop(&store);return 0;
 case 6:return sizeof(store);
 case 7:return cp_pair_verify_begin(&pair,epoch,now);
 case 8:return cp_pair_verify_handle(&pair,epoch,request,request_bytes,&store.identity,rng,cp_store_lookup,&store,now);
 case 9:return cp_pair_verify_output(&pair,epoch,&observed,&observed_bytes,&observed_token,now);
 case 10:return cp_pair_verify_sent(&pair,epoch,token,now);
 case 11:return cp_pair_verify_claim_keys(&pair,epoch,read_key,write_key);
 case 12:cp_pair_verify_stop(&pair);return 0;
 case 13:for(i=0;i<sizeof(store);i++)if(((uint8_t*)&store)[i])return 0;return 1;
 case 20:{static const uint16_t dir[]={'\\','P','r','i','v','a','t','e',0};return cp_ce_store_init(&ce,dir);}
 case 21:return cp_ce_store_read(&ce,0,out,api_cap,&observed_bytes);
 case 22:return cp_ce_store_write(&ce,1,disk[0],1280);
 case 23:return cp_ce_store_close(&ce);
 case 24:return cp_ce_pair_random(0,out,48);
 case 25:return cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&ce);
 case 26:return cp_store_provision(&store,cp_ce_store_read,cp_ce_store_write,&ce,rng);
 }return 99;}
