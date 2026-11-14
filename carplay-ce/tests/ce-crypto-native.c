/* Original-ROM primitive probe. Deterministic fixture keys only. */
#include "crypto.h"
typedef void* H;
extern uint32_t GetFileAttributesW(const uint16_t*);
extern H CreateFileW(const uint16_t*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);
extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CeGenRandom(uint32_t,void*);
extern void ExitThread(uint32_t);
#define W(p) ((const uint16_t*)L##p)
static uint8_t output[2048],temporary[256],sealed[256],key[32],peer[32],nonce[12],signature[64],pub[32],random1[32],random2[32];
static uint32_t status[32]={0x43525a41,1},used;
static const uint8_t message[]="Azera pairing primitive native CE test",ad[]="control",salt[]="Pair-Verify-Encrypt-Salt",info[]="Pair-Verify-Encrypt-Info";
static int write(const uint16_t*path,const void*p,uint32_t bytes){H f;uint32_t n=0;int r;f=CreateFileW(path,0x40000000u,0,0,2,0,0);if(f==(H)0xffffffffu)return 0;r=WriteFile(f,p,bytes,&n,0)&&n==bytes;FlushFileBuffers(f);CloseHandle(f);return r;}
static void append(const uint8_t*p,uint32_t n){uint32_t i;for(i=0;i<n;i++)output[used++]=p[i];}
static int zero(const uint8_t*p,uint32_t n){uint32_t i,v=0;for(i=0;i<n;i++)v|=p[i];return !v;}
void CollectorEntry(void){uint32_t i,n=0,sn=0;static const uint16_t done[]=L"\xfeffnative crypto complete";
 if(GetFileAttributesW(W("\\DiskB\\AZERA-CRYPTO-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 for(i=0;i<32;i++){key[i]=(uint8_t)(i+1);peer[i]=(uint8_t)(100+i);}for(i=0;i<12;i++)nonce[i]=(uint8_t)i;
 status[2]=cp_crypto_sha512(temporary,message,sizeof message-1);append(temporary,64);
 status[3]=cp_crypto_hmac(temporary,key,32,message,sizeof message-1);append(temporary,64);
 status[4]=cp_crypto_hkdf32(temporary,key,32,salt,sizeof salt-1,info,sizeof info-1);append(temporary,32);
 status[5]=cp_crypto_x_public(temporary,key);append(temporary,32);
 status[6]=cp_crypto_x_shared(temporary,key,peer);append(temporary,32);
 status[7]=cp_crypto_ed_public(pub,key);append(pub,32);
 status[8]=cp_crypto_ed_sign(signature,key,message,sizeof message-1);append(signature,64);
 status[9]=cp_crypto_ed_verify(signature,pub,message,sizeof message-1);
 status[10]=cp_crypto_seal(sealed,sizeof sealed,&sn,key,nonce,ad,sizeof ad-1,message,sizeof message-1);append(sealed,sn);
 status[11]=cp_crypto_open(temporary,sizeof temporary,&n,key,nonce,ad,sizeof ad-1,sealed,sn);append(temporary,n);
 signature[0]^=1;status[12]=cp_crypto_ed_verify(signature,pub,message,sizeof message-1)==CP_CRYPTO_AUTH;
 if(sn){sealed[sn-1]^=1;status[13]=cp_crypto_open(temporary,sizeof temporary,&n,key,nonce,ad,sizeof ad-1,sealed,sn)==CP_CRYPTO_AUTH&&n==0&&zero(temporary,sizeof temporary);}
 cp_crypto_wipe(peer,32);status[14]=cp_crypto_x_shared(temporary,key,peer)==CP_CRYPTO_AUTH&&zero(temporary,32);
 status[15]=CeGenRandom(32,random1)!=0;status[16]=CeGenRandom(32,random2)!=0;
 status[17]=!zero(random1,32)&&!zero(random2,32);for(i=0;i<32;i++)random1[i]^=random2[i];status[18]=!zero(random1,32);
 cp_crypto_wipe(random1,32);cp_crypto_wipe(random2,32);cp_crypto_wipe(key,32);cp_crypto_wipe(temporary,sizeof temporary);status[19]=zero(key,32)&&zero(temporary,sizeof temporary)&&zero(random1,32)&&zero(random2,32);
 status[20]=used;status[21]=write(W("\\DiskB\\crypto-output.bin"),output,used);
 if(write(W("\\DiskB\\crypto-info.bin"),status,sizeof status))write(W("\\DiskB\\crypto-result.txt"),done,sizeof done-2);
 ExitThread(0);
}
