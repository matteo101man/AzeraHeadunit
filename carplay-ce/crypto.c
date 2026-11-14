/* SPDX-License-Identifier: GPL-3.0-or-later
 * Pairing primitives, backed by unmodified BSD-2-Clause Monocypher. */
#include "crypto.h"
#include "third_party/monocypher/src/monocypher.h"
#include "third_party/monocypher/src/optional/monocypher-ed25519.h"
static const uint8_t crypto_empty[1]={0};
static int cp_crypto_input(const uint8_t*p,uint32_t n){return n<=CP_CRYPTO_MAX&&(!n||p);}
static const uint8_t*cp_crypto_data(const uint8_t*p){return p?p:crypto_empty;}
void cp_crypto_wipe(void*p,uint32_t n){if(p)crypto_wipe(p,n);}
static uint32_t cp_crypto_bad(uint8_t*out,uint32_t n){cp_crypto_wipe(out,n);return CP_CRYPTO_INVALID;}
uint32_t cp_crypto_sha512(uint8_t*out,const uint8_t*p,uint32_t n){if(!out||!cp_crypto_input(p,n))return cp_crypto_bad(out,64);crypto_sha512(out,cp_crypto_data(p),n);return 0;}
uint32_t cp_crypto_hmac(uint8_t*out,const uint8_t*k,uint32_t kn,const uint8_t*p,uint32_t n){if(!out||!cp_crypto_input(k,kn)||!cp_crypto_input(p,n))return cp_crypto_bad(out,64);crypto_sha512_hmac(out,cp_crypto_data(k),kn,cp_crypto_data(p),n);return 0;}
uint32_t cp_crypto_hkdf32(uint8_t*out,const uint8_t*k,uint32_t kn,const uint8_t*s,uint32_t sn,const uint8_t*i,uint32_t in){if(!out||!cp_crypto_input(k,kn)||!cp_crypto_input(s,sn)||!cp_crypto_input(i,in))return cp_crypto_bad(out,32);crypto_sha512_hkdf(out,32,cp_crypto_data(k),kn,cp_crypto_data(s),sn,cp_crypto_data(i),in);return 0;}
uint32_t cp_crypto_x_public(uint8_t*out,const uint8_t*secret){if(!out||!secret)return cp_crypto_bad(out,32);crypto_x25519_public_key(out,secret);return 0;}
uint32_t cp_crypto_x_shared(uint8_t*out,const uint8_t*secret,const uint8_t*peer){uint32_t i,nonzero=0;if(!out||!secret||!peer)return cp_crypto_bad(out,32);crypto_x25519(out,secret,peer);for(i=0;i<32;i++)nonzero|=out[i];if(!nonzero){cp_crypto_wipe(out,32);return CP_CRYPTO_AUTH;}return 0;}
uint32_t cp_crypto_ed_public(uint8_t*out,const uint8_t*seed){uint8_t copy[32],secret[64];uint32_t i;if(!out||!seed)return cp_crypto_bad(out,32);for(i=0;i<32;i++)copy[i]=seed[i];crypto_ed25519_key_pair(secret,out,copy);crypto_wipe(secret,sizeof secret);crypto_wipe(copy,sizeof copy);return 0;}
uint32_t cp_crypto_ed_sign(uint8_t*out,const uint8_t*seed,const uint8_t*p,uint32_t n){uint8_t copy[32],secret[64],pub[32];uint32_t i;if(!out||!seed||!cp_crypto_input(p,n))return cp_crypto_bad(out,64);for(i=0;i<32;i++)copy[i]=seed[i];crypto_ed25519_key_pair(secret,pub,copy);crypto_ed25519_sign(out,secret,cp_crypto_data(p),n);crypto_wipe(secret,sizeof secret);crypto_wipe(copy,sizeof copy);crypto_wipe(pub,sizeof pub);return 0;}
uint32_t cp_crypto_ed_verify(const uint8_t*signature,const uint8_t*pub,const uint8_t*p,uint32_t n){if(!signature||!pub||!cp_crypto_input(p,n))return CP_CRYPTO_INVALID;return crypto_ed25519_check(signature,pub,cp_crypto_data(p),n)?CP_CRYPTO_AUTH:0;}
static int cp_crypto_destination(uint8_t*out,uint32_t cap,uint32_t*n){if(n)*n=0;if(cap>CP_CRYPTO_MAX+16)return 0;if(out)crypto_wipe(out,cap);return out&&n;}
uint32_t cp_crypto_seal(uint8_t*out,uint32_t cap,uint32_t*n,const uint8_t*key,const uint8_t*nonce,const uint8_t*ad,uint32_t an,const uint8_t*plain,uint32_t bytes){crypto_aead_ctx ctx;
 if(!cp_crypto_destination(out,cap,n)||!key||!nonce||!cp_crypto_input(ad,an)||!cp_crypto_input(plain,bytes)||cap<16||bytes>cap-16)return CP_CRYPTO_INVALID;
 crypto_aead_init_ietf(&ctx,key,nonce);crypto_aead_write(&ctx,out,out+bytes,cp_crypto_data(ad),an,cp_crypto_data(plain),bytes);crypto_wipe(&ctx,sizeof ctx);*n=bytes+16;return 0;
}
uint32_t cp_crypto_open(uint8_t*out,uint32_t cap,uint32_t*n,const uint8_t*key,const uint8_t*nonce,const uint8_t*ad,uint32_t an,const uint8_t*sealed,uint32_t bytes){crypto_aead_ctx ctx;int r;
 if(!cp_crypto_destination(out,cap,n)||!key||!nonce||!cp_crypto_input(ad,an)||!sealed||bytes<16||bytes>CP_CRYPTO_MAX+16||bytes-16>cap)return CP_CRYPTO_INVALID;
 crypto_aead_init_ietf(&ctx,key,nonce);r=crypto_aead_read(&ctx,out,sealed+bytes-16,cp_crypto_data(ad),an,sealed,bytes-16);crypto_wipe(&ctx,sizeof ctx);
 if(r){crypto_wipe(out,cap);return CP_CRYPTO_AUTH;}*n=bytes-16;return 0;
}
