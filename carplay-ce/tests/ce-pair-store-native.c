/* Original-ROM persistence fixture, exclusively under emulator DiskB. */
#include "pair-store.c"
#include "ce-pair-store.c"
#include "pair-verify.c"
#include "tlv8.c"
typedef void* H;
#define W(s) ((const uint16_t*)L##s)
extern uint32_t GetFileAttributesW(const uint16_t*);
extern void ExitThread(uint32_t);
static CP_PAIR_STORE store;static CP_CE_PAIR_STORE ce;static CP_PAIR_VERIFY pair;
static uint8_t key[32],found[32],input[8192],slot_copy[1280],random1[48],random2[48];static uint32_t result[32]={0x53505a41,1},rng_calls;
static int save(const uint16_t*path,const void*p,uint32_t bytes){H h;uint32_t n=0;int ok;h=CreateFileW(path,0x40000000u,0,0,2,0,0);if(h==(H)0xffffffffu)return 0;ok=WriteFile(h,p,bytes,&n,0)&&n==bytes;if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;return ok;}
static int read_file(const uint16_t*path,void*p,uint32_t cap,uint32_t*bytes){H h;int ok;h=CreateFileW(path,0x80000000u,0,0,3,0,0);if(h==(H)0xffffffffu)return 0;ok=ReadFile(h,p,cap,bytes,0);if(!CloseHandle(h))ok=0;return ok;}
static uint32_t fixture_random(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;rng_calls++;for(i=0;i<n;i++)p[i]=(uint8_t)(i+1);return 0;}
static uint32_t pair_random(void*u,uint8_t*p,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)p[i]=(uint8_t)(i+71);return 0;}
static uint32_t erased(const void*p,uint32_t n){uint32_t i,all=0;for(i=0;i<n;i++)all|=((const uint8_t*)p)[i];return !all;}
static int reopen(void){cp_store_stop(&store);if(cp_ce_store_close(&ce))return 0;return !cp_ce_store_init(&ce,W("\\DiskB"))&&!cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&ce);}
static int handshake(void){uint32_t n,t;const uint8_t*p;
 if(cp_pair_verify_begin(&pair,71,1000)||!read_file(W("\\DiskB\\pair-M1.bin"),input,sizeof input,&n)||cp_pair_verify_handle(&pair,71,input,n,&store.identity,pair_random,cp_store_lookup,&store,1000)||cp_pair_verify_output(&pair,71,&p,&n,&t,1000))return 0;
 if(!save(W("\\DiskB\\pair-M2.out"),p,n)||cp_pair_verify_sent(&pair,71,t,1000)||!read_file(W("\\DiskB\\pair-M3.bin"),input,sizeof input,&n)||cp_pair_verify_handle(&pair,71,input,n,&store.identity,pair_random,cp_store_lookup,&store,1000)||cp_pair_verify_output(&pair,71,&p,&n,&t,1000))return 0;
 if(!save(W("\\DiskB\\pair-M4.out"),p,n)||cp_pair_verify_sent(&pair,71,t,1000)||cp_pair_verify_claim_keys(&pair,71,random1,random2))return 0;
 return save(W("\\DiskB\\pair-read.out"),random1,32)&&save(W("\\DiskB\\pair-write.out"),random2,32);
}
static void exercise(void){uint32_t n,was,i,diff=0;static const uint8_t id[]="phone";
 if(cp_ce_store_init(&ce,W("\\DiskB")))return;result[2]=cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&ce)==CP_STORE_MISSING;
 result[3]=cp_store_provision(&store,cp_ce_store_read,cp_ce_store_write,&ce,fixture_random)==0&&store.generation==1;if(!result[3])return;
 if(!read_file(W("\\DiskB\\controller-key.bin"),key,32,&n)||n!=32)return;
 result[4]=cp_store_enroll(&store,id,5,key)==0&&store.generation==2;result[5]=reopen()&&!cp_store_lookup(&store,id,5,found)&&ps_equal(key,found,32);
 result[6]=handshake();result[7]=cp_store_remove(&store,id,5)==0&&store.generation==3;
 result[8]=reopen()&&cp_store_lookup(&store,id,5,found)==CP_STORE_MISSING&&erased(found,32);
 result[9]=cp_store_enroll(&store,id,5,key)==0&&store.generation==4;
 result[10]=cp_ce_store_read(&ce,1,slot_copy,1280,&n)==0&&n==1280;
 if(!result[10])return;slot_copy[1216]^=1;cp_store_stop(&store);
 if(cp_ce_store_write(&ce,1,slot_copy,1280))return;
 result[11]=cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&ce)==CP_STORE_CORRUPT&&erased(&store,sizeof store);
 was=rng_calls;result[12]=cp_store_provision(&store,cp_ce_store_read,cp_ce_store_write,&ce,fixture_random)==CP_STORE_CORRUPT&&was==rng_calls&&cp_store_lookup(&store,id,5,found)==CP_STORE_CLOSED;
 /* Explicit test-only restoration of captured valid bytes; no auto-repair. */
 slot_copy[1216]^=1;result[13]=cp_ce_store_write(&ce,1,slot_copy,1280)==0&&cp_store_load(&store,cp_ce_store_read,cp_ce_store_write,&ce)==0&&cp_store_lookup(&store,id,5,found)==0&&ps_equal(found,key,32);
 cp_store_stop(&store);result[14]=erased(&store,sizeof store);result[15]=cp_ce_store_close(&ce)==0&&erased(&ce,sizeof ce);
 result[16]=cp_ce_pair_random(0,random1,48)==0&&cp_ce_pair_random(0,random2,48)==0;for(i=0;i<48;i++)diff|=random1[i]^random2[i];result[17]=diff!=0&&!erased(random1,48)&&!erased(random2,48);
 result[18]=rng_calls==1;result[19]=sizeof store;result[20]=CP_STORE_WIRE_BYTES;
}
void CollectorEntry(void){static const uint16_t done[]=L"\xfeff" L"pair store complete";
 if(GetFileAttributesW(W("\\DiskB\\AZERA-STORE-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 exercise();cp_store_stop(&store);cp_ce_store_close(&ce);cp_pair_verify_stop(&pair);cp_crypto_wipe(input,sizeof input);cp_crypto_wipe(slot_copy,sizeof slot_copy);cp_crypto_wipe(key,sizeof key);cp_crypto_wipe(found,sizeof found);cp_crypto_wipe(random1,sizeof random1);cp_crypto_wipe(random2,sizeof random2);
 save(W("\\DiskB\\store-info.bin"),result,sizeof result);save(W("\\DiskB\\store-result.txt"),done,sizeof done-2);ExitThread(0);
}
