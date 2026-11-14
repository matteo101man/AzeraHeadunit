/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI srp.rs by Lasse Heitgres, see LICENSE/NOTICE.
 * Fixed-buffer arithmetic uses unchanged MIT-licensed BearSSL i15 routines. */
#include "srp.h"
#include "third_party/bearssl/src/inner.h"
static const char srp_prime[]=
"FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74"
"020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B0A6DF25F1437"
"4FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
"EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3DC2007CB8A163BF05"
"98DA48361C55D39A69163FA8FD24CF5F83655D23DCA3AD961C62F356208552BB"
"9ED529077096966D670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B"
"E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF6955817183"
"995497CEA956AE515D2261898FA051015728E5A8AAAC42DAD33170D04507A33A"
"85521ABDF1CBA64ECFB850458DBEF0A8AEA71575D060C7DB3970F85A6E1E4C7AB"
"F5AE8CDB0933D71E8C94E04A25619DCEE3D2261AD2EE6BF12FFA06D98A0864D8"
"7602733EC86A64521F2B18177B200CBBE117577A615D6C770988C0BAD946E208"
"E24FA074E5AB3143DB5BFCE0FD108E4B82D120A93AD2CAFFFFFFFFFFFFFFFF";
typedef char sr_group_size_check[sizeof(srp_prime)==769?1:-1];
static void sr_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static uint32_t sr_nonzero(const uint8_t*p,uint32_t n){uint32_t any=0;while(n--)any|=*p++;return any;}
static uint8_t sr_hex(char c){return (uint8_t)(c<='9'?c-'0':c-'A'+10);}
static void sr_prime(uint8_t*p){uint32_t i;for(i=0;i<384;i++)p[i]=(uint8_t)(sr_hex(srp_prime[i*2])*16+sr_hex(srp_prime[i*2+1]));}
void cp_srp_stop(CP_SRP*c){if(c)cp_crypto_wipe(c,sizeof(*c));}
static uint32_t sr_fail(CP_SRP*c,uint32_t r){cp_srp_stop(c);return r;}
static void sr_scratch(CP_SRP*c){cp_crypto_wipe(c->a,sizeof(c->a));cp_crypto_wipe(c->x,sizeof(c->x));cp_crypto_wipe(c->y,sizeof(c->y));cp_crypto_wipe(c->z,sizeof(c->z));cp_crypto_wipe(c->tmp,sizeof(c->tmp));cp_crypto_wipe(c->scratch,sizeof(c->scratch));cp_crypto_wipe(c->digest,sizeof(c->digest));}
static uint32_t sr_pow(CP_SRP*c,uint16_t*x,const uint8_t*e,uint32_t bytes){return br_i15_modpow_opt(x,e,bytes,c->n,br_i15_ninv15(c->n[1]),c->tmp,6800);}
uint32_t cp_srp_begin(CP_SRP*c,const uint8_t*id,uint32_t in,const uint8_t*password,uint32_t pn,const uint8_t*salt,const uint8_t*secret){uint32_t carry,borrow;
 if(!c||c->state)return CP_SRP_INVALID;if(!id||!in||in>64||!password||!pn||pn>64||!salt||!secret||!sr_nonzero(secret,32))return sr_fail(c,CP_SRP_INVALID);
 cp_srp_stop(c);sr_copy(c->salt,salt,16);sr_copy(c->private_key,secret,32);cp_crypto_sha512(c->identity_hash,id,in);
 sr_copy(c->scratch,id,in);c->scratch[in]=':';sr_copy(c->scratch+in+1,password,pn);cp_crypto_sha512(c->digest,c->scratch,in+1+pn);
 sr_copy(c->scratch,salt,16);sr_copy(c->scratch+16,c->digest,64);cp_crypto_sha512(c->digest,c->scratch,80);
 sr_prime(c->scratch);br_i15_decode(c->n,c->scratch,384);br_i15_zero(c->v,c->n[0]);c->v[1]=5;
 if(!sr_pow(c,c->v,c->digest,64))return sr_fail(c,CP_SRP_INVALID);
 br_i15_zero(c->y,c->n[0]);c->y[1]=5;if(!sr_pow(c,c->y,secret,32))return sr_fail(c,CP_SRP_INVALID);
 sr_prime(c->scratch);cp_crypto_wipe(c->scratch+384,384);c->scratch[767]=5;cp_crypto_sha512(c->digest,c->scratch,768);
 if(!br_i15_decode_mod(c->x,c->digest,64,c->n))return sr_fail(c,CP_SRP_INVALID);br_i15_to_monty(c->x,c->n);br_i15_montymul(c->z,c->x,c->v,c->n,br_i15_ninv15(c->n[1]));
 carry=br_i15_add(c->z,c->y,1);borrow=br_i15_sub(c->z,c->n,0);br_i15_sub(c->z,c->n,carry|(1-borrow));if(br_i15_iszero(c->z))return sr_fail(c,CP_SRP_INVALID);
 br_i15_encode(c->public_key,384,c->z);sr_scratch(c);c->state=CP_SRP_READY;return 0;
}
uint32_t cp_srp_verify(CP_SRP*c,const uint8_t*client,uint32_t bytes,const uint8_t*proof){uint32_t i,first=0,different=0;uint8_t key[64],server[64];
 if(!c||c->state!=CP_SRP_READY)return CP_SRP_INVALID;
 if(!client||!bytes||bytes>384||!proof)return sr_fail(c,CP_SRP_INVALID);
 if(!br_i15_decode_mod(c->a,client,bytes,c->n)||br_i15_iszero(c->a))return sr_fail(c,CP_SRP_AUTH);
 br_i15_encode(c->scratch,384,c->a);sr_copy(c->scratch+384,c->public_key,384);cp_crypto_sha512(c->digest,c->scratch,768);if(!sr_nonzero(c->digest,64))return sr_fail(c,CP_SRP_AUTH);
 sr_copy(c->x,c->v,sizeof(c->x));if(!sr_pow(c,c->x,c->digest,64))return sr_fail(c,CP_SRP_INVALID);
 br_i15_to_monty(c->a,c->n);br_i15_montymul(c->y,c->a,c->x,c->n,br_i15_ninv15(c->n[1]));if(!sr_pow(c,c->y,c->private_key,32))return sr_fail(c,CP_SRP_INVALID);
 br_i15_encode(c->scratch,384,c->y);while(first<383&&!c->scratch[first])first++;cp_crypto_sha512(c->session_key,c->scratch+first,384-first);
 sr_prime(c->scratch);cp_crypto_sha512(c->digest,c->scratch,384);c->scratch[0]=5;cp_crypto_sha512(c->server_proof,c->scratch,1);
 for(i=0;i<64;i++)c->scratch[i]=c->digest[i]^c->server_proof[i];sr_copy(c->scratch+64,c->identity_hash,64);sr_copy(c->scratch+128,c->salt,16);
 cp_crypto_wipe(c->scratch+144,384);sr_copy(c->scratch+144+384-bytes,client,bytes);sr_copy(c->scratch+528,c->public_key,384);sr_copy(c->scratch+912,c->session_key,64);cp_crypto_sha512(c->digest,c->scratch,976);
 for(i=0;i<64;i++)different|=c->digest[i]^proof[i];if(different)return sr_fail(c,CP_SRP_AUTH);
 cp_crypto_wipe(c->scratch,384);sr_copy(c->scratch+384-bytes,client,bytes);sr_copy(c->scratch+384,proof,64);sr_copy(c->scratch+448,c->session_key,64);cp_crypto_sha512(c->server_proof,c->scratch,512);
 sr_copy(key,c->session_key,64);sr_copy(server,c->server_proof,64);cp_srp_stop(c);sr_copy(c->session_key,key,64);sr_copy(c->server_proof,server,64);c->state=CP_SRP_VERIFIED;cp_crypto_wipe(key,64);cp_crypto_wipe(server,64);return 0;
}
uint32_t cp_srp_claim(CP_SRP*c,uint8_t*key,uint8_t*proof){if(key)cp_crypto_wipe(key,64);if(proof)cp_crypto_wipe(proof,64);if(!c||!key||!proof||c->state!=CP_SRP_VERIFIED)return CP_SRP_INVALID;sr_copy(key,c->session_key,64);sr_copy(proof,c->server_proof,64);cp_srp_stop(c);return 0;}
