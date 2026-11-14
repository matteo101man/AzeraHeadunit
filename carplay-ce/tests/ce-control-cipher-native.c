/* Native CE pair-verify/cipher interoperability with independent file peer.
 * Deterministic fixture keys only; no phone, TCP or USB transport in this probe. */
#include "pair-verify.c"
#include "tlv8.c"
#include "control-cipher.c"
typedef void* H;
#define W(s) ((const uint16_t*)L##s)
extern uint32_t GetFileAttributesW(const uint16_t*);
extern H CreateFileW(const uint16_t*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);
extern int ReadFile(H,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern void ExitThread(uint32_t);
static CP_PAIR_VERIFY pair;static CP_CONTROL_CIPHER cipher;static CP_PAIR_IDENTITY identity;
static uint8_t input[98304],plain[65535],controller_key[32];static uint32_t result[32]={0x45435a41,1};static H output;
static int read(const uint16_t*path,uint8_t*p,uint32_t cap,uint32_t*n){H f;int ok;f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu)return 0;ok=ReadFile(f,p,cap,n,0);if(!CloseHandle(f))ok=0;return ok;}
static int save(const uint16_t*path,const void*p,uint32_t bytes){H f;uint32_t n=0;int ok;f=CreateFileW(path,0x40000000u,0,0,2,0,0);if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,bytes,&n,0)&&n==bytes;FlushFileBuffers(f);if(!CloseHandle(f))ok=0;return ok;}
static uint32_t random_bytes(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(i+71);return 0;}
static uint32_t lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return 0;}
static int handshake(void){uint32_t n,t,i;const uint8_t*p;for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];identity.id_bytes=12;for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);
 if(!read(W("\\DiskB\\controller-key.bin"),controller_key,32,&n)||n!=32)return 0;
 if(cp_pair_verify_begin(&pair,71,1000)||!read(W("\\DiskB\\pair-M1.bin"),input,sizeof input,&n)||cp_pair_verify_handle(&pair,71,input,n,&identity,random_bytes,lookup,0,1000)||cp_pair_verify_output(&pair,71,&p,&n,&t,1000))return 0;
 result[2]=save(W("\\DiskB\\pair-M2.out"),p,n);result[3]=cp_cipher_from_pair(&cipher,&pair,71)==CP_CIPHER_STALE;
 if(cp_pair_verify_sent(&pair,71,t,1000)||!read(W("\\DiskB\\pair-M3.bin"),input,sizeof input,&n)||cp_pair_verify_handle(&pair,71,input,n,&identity,random_bytes,lookup,0,1000)||cp_pair_verify_output(&pair,71,&p,&n,&t,1000))return 0;
 result[4]=save(W("\\DiskB\\pair-M4.out"),p,n);result[5]=cp_cipher_from_pair(&cipher,&pair,71)==CP_CIPHER_STALE;
 result[6]=cp_pair_verify_sent(&pair,71,t,1000)==0&&cp_cipher_from_pair(&cipher,&pair,71)==0;return result[6];}
static int flush_record(void){const uint8_t*p;uint32_t n,t,take,wrote,r;
 while(cipher.tx_bytes){if(cp_cipher_output(&cipher,71,&p,&n,&t,1000))return 0;take=n>257?257:n;wrote=0;r=WriteFile(output,p,take,&wrote,0);if(!r||wrote!=take||cp_cipher_advance(&cipher,71,t,wrote,1000))return 0;result[12]++;}return 1;}
static int records(void){const uint8_t*p;uint32_t total,at=0,chunk,used,n,t,r,i,offset,take;
 if(!read(W("\\DiskB\\cipher-input.bin"),input,sizeof input,&total))return 0;
 output=CreateFileW(W("\\DiskB\\cipher-output.bin"),0x40000000u,0,0,2,0,0);if(output==(H)0xffffffffu){output=0;return 0;}
 while(at<total){chunk=total-at;if(chunk>127)chunk=127;r=cp_cipher_feed(&cipher,71,input+at,chunk,&used,1000);at+=used;if(r!=CP_CIPHER_OK&&r!=CP_CIPHER_WAIT)return 0;if(r==CP_CIPHER_WAIT)continue;
  if(cp_cipher_plain(&cipher,71,&p,&n,&t,1000)||n>sizeof plain)return 0;for(i=0;i<n;i++)plain[i]=p[i];if(cp_cipher_consume(&cipher,71,t,1000))return 0;
  result[9]++;result[10]+=n;if(n>result[11])result[11]=n;offset=0;do{take=n-offset;if(take>16384)take=16384;if(cp_cipher_seal(&cipher,71,plain+offset,take,1000)||!flush_record())return 0;result[13]++;offset+=take;}while(offset<n);cp_crypto_wipe(plain,sizeof plain);
 }
 result[14]=cp_cipher_eof(&cipher,71,1000)==0;if(!FlushFileBuffers(output)||!CloseHandle(output))return 0;output=0;return result[14];}
void CollectorEntry(void){uint32_t i,nonzero=0,tokens;static const uint16_t done[]=L"\xfeff" L"encrypted control complete";
 if(GetFileAttributesW(W("\\DiskB\\AZERA-CIPHER-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 result[7]=handshake();if(result[7])result[8]=records();if(output){CloseHandle(output);output=0;}
 tokens=cipher.next_token;cp_cipher_stop(&cipher);result[18]=cp_cipher_from_pair(&cipher,&pair,71)==CP_CIPHER_STALE&&!cipher.active&&pair.state==CP_PV_CLAIMED;cp_pair_verify_stop(&pair);cp_crypto_wipe(&identity,sizeof identity);cp_crypto_wipe(plain,sizeof plain);cp_crypto_wipe(input,sizeof input);cp_crypto_wipe(controller_key,sizeof controller_key);
 for(i=0;i<sizeof cipher;i++)if(i<28||i>=32)nonzero|=((uint8_t*)&cipher)[i];result[15]=nonzero==0&&tokens==cipher.next_token;
 nonzero=0;for(i=0;i<sizeof pair;i++)if(i<16||i>=20)nonzero|=((uint8_t*)&pair)[i];result[16]=nonzero==0;
 result[17]=!output;save(W("\\DiskB\\cipher-info.bin"),result,sizeof result);save(W("\\DiskB\\cipher-result.txt"),done,sizeof done-2);ExitThread(0);
}
