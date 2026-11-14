/* Original-ROM SRP arithmetic fixture, deterministic test keys only. */
#include "srp.h"
typedef void* H;
#define W(s) ((const uint16_t*)L##s)
extern uint32_t GetFileAttributesW(const uint16_t*);
extern H CreateFileW(const uint16_t*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);
extern int ReadFile(H,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern uint32_t GetTickCount(void);
extern void ExitThread(uint32_t);
static CP_SRP owner;static uint8_t client[384],proof[64],secret[32],salt[16],output[512];static uint32_t results[32]={0x52535a41,1};
static int save(const uint16_t*path,const void*p,uint32_t bytes){H h;uint32_t n=0;int ok;h=CreateFileW(path,0x40000000u,0,0,2,0,0);if(h==(H)0xffffffffu)return 0;ok=WriteFile(h,p,bytes,&n,0)&&n==bytes;if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;return ok;}
static int read_file(const uint16_t*path,void*p,uint32_t cap){H h;uint32_t n=0;int ok;h=CreateFileW(path,0x80000000u,0,0,3,0,0);if(h==(H)0xffffffffu)return 0;ok=ReadFile(h,p,cap,&n,0)&&n==cap;if(!CloseHandle(h))ok=0;return ok;}
static uint32_t erased(const void*p,uint32_t n){uint32_t i,any=0;for(i=0;i<n;i++)any|=((const uint8_t*)p)[i];return !any;}
static int exercise(void){uint32_t i,t;const uint8_t username[]="Pair-Setup",password[]="3939";
 for(i=0;i<16;i++)salt[i]=(uint8_t)i;for(i=0;i<32;i++)secret[i]=(uint8_t)(i+1);
 if(!read_file(W("\\DiskB\\srp-client.bin"),client,384)||!read_file(W("\\DiskB\\srp-proof.bin"),proof,64))return 0;
 t=GetTickCount();results[2]=cp_srp_begin(&owner,username,10,password,4,salt,secret);results[10]=GetTickCount()-t;if(results[2])return 0;
 for(i=0;i<384;i++)output[i]=owner.public_key[i];results[3]=cp_srp_claim(&owner,output+384,output+448)==CP_SRP_INVALID;
 t=GetTickCount();results[4]=cp_srp_verify(&owner,client,384,proof);results[11]=GetTickCount()-t;if(results[4])return 0;
 results[5]=erased((const uint8_t*)&owner+4,sizeof(owner)-132);results[6]=cp_srp_claim(&owner,output+384,output+448)==0;results[7]=erased(&owner,sizeof owner);results[8]=save(W("\\DiskB\\srp-output.bin"),output,sizeof output);
 results[9]=cp_srp_claim(&owner,output+384,output+448)==CP_SRP_INVALID&&erased(output+384,128);results[12]=sizeof owner;return 1;
}
void CollectorEntry(void){static const uint16_t done[]=L"\xfeff" L"native SRP complete";
 if(GetFileAttributesW(W("\\DiskB\\AZERA-SRP-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}results[13]=exercise();cp_srp_stop(&owner);cp_crypto_wipe(secret,sizeof secret);cp_crypto_wipe(salt,sizeof salt);cp_crypto_wipe(client,sizeof client);cp_crypto_wipe(proof,sizeof proof);cp_crypto_wipe(output,sizeof output);
 save(W("\\DiskB\\srp-info.bin"),results,sizeof results);save(W("\\DiskB\\srp-result.txt"),done,sizeof done-2);ExitThread(0);
}
