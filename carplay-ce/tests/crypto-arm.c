/* Explicit API fixture; secrets are deterministic test bytes only. */
#include "crypto.h"
uint8_t msg[65552],key[65536],salt[65536],info[65536],pub[32],nonce[12],signature[64],output[65552];
uint32_t msg_bytes,key_bytes,salt_bytes,info_bytes,capacity=65552,output_bytes,nulls;
#define ARG(p,bit) ((nulls&(1u<<bit))?0:(p))
uint32_t Run(uint32_t op){uint32_t r=1;output_bytes=0;
 switch(op){
 case 1:r=cp_crypto_sha512(output,ARG(msg,0),msg_bytes);if(!r)output_bytes=64;break;
 case 2:r=cp_crypto_hmac(output,ARG(key,1),key_bytes,ARG(msg,0),msg_bytes);if(!r)output_bytes=64;break;
 case 3:r=cp_crypto_hkdf32(output,ARG(key,1),key_bytes,ARG(salt,2),salt_bytes,ARG(info,3),info_bytes);if(!r)output_bytes=32;break;
 case 4:r=cp_crypto_x_public(output,ARG(key,1));if(!r)output_bytes=32;break;
 case 5:r=cp_crypto_x_shared(output,ARG(key,1),ARG(pub,4));if(!r)output_bytes=32;break;
 case 6:r=cp_crypto_ed_public(output,ARG(key,1));if(!r)output_bytes=32;break;
 case 7:r=cp_crypto_ed_sign(output,ARG(key,1),ARG(msg,0),msg_bytes);if(!r)output_bytes=64;break;
 case 8:r=cp_crypto_ed_verify(ARG(signature,5),ARG(pub,4),ARG(msg,0),msg_bytes);break;
 case 9:r=cp_crypto_seal(output,capacity,&output_bytes,ARG(key,1),ARG(nonce,6),ARG(salt,2),salt_bytes,ARG(msg,0),msg_bytes);break;
 case 10:r=cp_crypto_open(output,capacity,&output_bytes,ARG(key,1),ARG(nonce,6),ARG(salt,2),salt_bytes,ARG(msg,0),msg_bytes);break;
 case 11:cp_crypto_wipe(output,capacity);r=0;break;
 }return r;
}
