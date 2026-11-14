/* Native standard enrollment and subsequent pair verification; fixture only. */
#include "pair-setup.c"
#include "pair-store.c"
#include "ce-pair-store.c"
#include "pair-verify.c"
#include "tlv8.c"
typedef void* H;
#define W(s) ((const uint16_t*)L##s)
extern uint32_t GetFileAttributesW(const uint16_t*);
extern void ExitThread(uint32_t);
static CP_PAIR_SETUP setup;static CP_PAIR_STORE store;static CP_CE_PAIR_STORE ce;static CP_PAIR_VERIFY pair;
static uint8_t input[8192],lookup_key[32],key[64],verify_keys[64];static uint32_t result[32]={0x45505a41,1},save_calls;
static int save_file(const uint16_t*path,const void*p,uint32_t bytes){H h;uint32_t n=0;int ok;h=CreateFileW(path,0x40000000u,0,0,2,0,0);if(h==(H)0xffffffffu)return 0;ok=WriteFile(h,p,bytes,&n,0)&&n==bytes;if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;return ok;}
static int read_file(const uint16_t*path,uint32_t*bytes){H h;int ok;h=CreateFileW(path,0x80000000u,0,0,3,0,0);if(h==(H)0xffffffffu)return 0;ok=ReadFile(h,input,sizeof input,bytes,0);if(!CloseHandle(h))ok=0;return ok;}
static uint32_t store_rng(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)p[i]=(uint8_t)(i+1);return 0;}
static uint32_t setup_rng(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)p[i]=(uint8_t)i;return 0;}
static uint32_t verify_rng(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)p[i]=(uint8_t)(i+71);return 0;}
static uint32_t save_phone(void*u,const uint8_t*id,uint32_t n,const uint8_t*public_key){save_calls++;return cp_store_enroll(u,id,n,public_key);}
static uint32_t erased(const void*p,uint32_t n){uint32_t i,any=0;for(i=0;i<n;i++)any|=((const uint8_t*)p)[i];return !any;}
static int setup_step(const uint16_t*request,const uint16_t*reply,uint32_t commit){const uint8_t*p;uint32_t n,t;if(!read_file(request,&n)||cp_setup_handle(&setup,71,input,n,1000)||cp_setup_output(&setup,71,&p,&n,&t,1000)||!save_file(reply,p,n))return 0;return !commit||!cp_setup_sent(&setup,71,t,1000);}
static int verify_step(const uint16_t*request,const uint16_t*reply){const uint8_t*p;uint32_t n,t;if(!read_file(request,&n)||cp_pair_verify_handle(&pair,72,input,n,&store.identity,verify_rng,cp_store_lookup,&store,1000)||cp_pair_verify_output(&pair,72,&p,&n,&t,1000)||!save_file(reply,p,n))return 0;return !cp_pair_verify_sent(&pair,72,t,1000);}
static void exercise(void){const uint8_t*wire;uint32_t n,t;static const uint8_t code[]="3939",phone[]="phone";CP_SETUP_CONFIG cfg;
 result[2]=cp_ce_store_init(&ce,W("\\DiskB"))==0&&cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&ce)==CP_STORE_MISSING;
 result[3]=cp_store_provision(&store,cp_ce_store_read,cp_ce_store_write,&ce,store_rng)==0;if(!result[3])return;
 cfg.identity=&store.identity;cfg.code=code;cfg.code_bytes=4;cfg.random=setup_rng;cfg.save=save_phone;cfg.user=&store;
 result[4]=cp_setup_begin(&setup,71,&cfg,1000)==0&&cp_store_lookup(&store,phone,5,lookup_key)==CP_STORE_MISSING;
 result[5]=setup_step(W("\\DiskB\\setup-M1.bin"),W("\\DiskB\\setup-M2.out"),1);if(!result[5])return;
 result[6]=setup_step(W("\\DiskB\\setup-M3.bin"),W("\\DiskB\\setup-M4.out"),1)&&cp_store_lookup(&store,phone,5,lookup_key)==CP_STORE_MISSING;if(!result[6])return;
 result[7]=setup_step(W("\\DiskB\\setup-M5.bin"),W("\\DiskB\\setup-M6.out"),0)&&setup.state==CP_PS_REPLY6&&cp_store_lookup(&store,phone,5,lookup_key)==0&&save_calls==1;if(!result[7])return;
 result[8]=cp_setup_claim(&setup,71,key,1000)==CP_PS_STALE&&erased(key,64);
 if(cp_setup_output(&setup,71,&wire,&n,&t,1000))return;
 result[9]=cp_setup_sent(&setup,71,t,1000)==0&&setup.state==CP_PS_COMPLETE;
 result[10]=cp_setup_claim(&setup,71,key,1000)==0&&save_file(W("\\DiskB\\setup-key.out"),key,64);
 cp_setup_stop(&setup);t=setup.next_token;setup.next_token=0;result[11]=erased(&setup,sizeof setup)&&t==3;setup.next_token=t;
 cp_store_stop(&store);if(cp_ce_store_close(&ce))return;
 result[12]=cp_ce_store_init(&ce,W("\\DiskB"))==0&&cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&ce)==0&&cp_store_lookup(&store,phone,5,lookup_key)==0;
 if(!result[12]||cp_pair_verify_begin(&pair,72,1000))return;
 result[13]=verify_step(W("\\DiskB\\verify-M1.bin"),W("\\DiskB\\verify-M2.out"))&&verify_step(W("\\DiskB\\verify-M3.bin"),W("\\DiskB\\verify-M4.out"));
 result[14]=cp_pair_verify_claim_keys(&pair,72,verify_keys,verify_keys+32)==0&&save_file(W("\\DiskB\\verify-keys.out"),verify_keys,64);
 cp_store_stop(&store);result[15]=erased(&store,sizeof store);result[16]=cp_ce_store_close(&ce)==0&&erased(&ce,sizeof ce);
 result[17]=cp_setup_claim(&setup,71,key,1000)==CP_PS_STALE&&erased(key,64);result[18]=save_calls==1;result[19]=sizeof setup;result[20]=sizeof store;
}
void CollectorEntry(void){static const uint16_t done[]=L"\xfeff" L"native enrollment complete";
 if(GetFileAttributesW(W("\\DiskB\\AZERA-ENROLL-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}exercise();cp_setup_stop(&setup);cp_store_stop(&store);cp_ce_store_close(&ce);cp_pair_verify_stop(&pair);cp_crypto_wipe(input,sizeof input);cp_crypto_wipe(key,sizeof key);cp_crypto_wipe(lookup_key,sizeof lookup_key);cp_crypto_wipe(verify_keys,sizeof verify_keys);
 save_file(W("\\DiskB\\setup-info.bin"),result,sizeof result);save_file(W("\\DiskB\\setup-result.txt"),done,sizeof done-2);ExitThread(0);
}
